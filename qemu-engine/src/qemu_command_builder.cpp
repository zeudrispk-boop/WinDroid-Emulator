#include "qemu_command_builder.hpp"

#include <unistd.h>
#include <sstream>

namespace windroid {

namespace {

std::string escapeQemuOptionValue(const std::string& val) {
    std::string out;
    out.reserve(val.size());
    for (char c : val) {
        if (c == ',') {
            out += ",,";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

} // namespace

std::string QemuCommandBuilder::formatDiskType(DiskFormat fmt) {
    switch (fmt) {
        case DiskFormat::QCOW2: return "qcow2";
        case DiskFormat::RAW_IMG: return "raw";
        case DiskFormat::VHD: return "vpc";
    }
    return "qcow2";
}

std::string QemuCommandBuilder::resolveQemuBinary(const VmConfig& config) {
    if (!config.qemuBinaryOverride.empty()) {
        return config.qemuBinaryOverride;
    }

    const char* binName = (config.arch == ArchType::AARCH64)
                              ? "qemu-system-aarch64"
                              : "qemu-system-x86_64";

    // Check Termux standard path first if running on Android/Termux
    std::string termuxBin = std::string("/data/data/com.termux/files/usr/bin/") + binName;
    if (access(termuxBin.c_str(), X_OK) == 0) {
        return termuxBin;
    }

    return binName;
}

std::vector<std::string> QemuCommandBuilder::buildArgs(const VmConfig& config,
                                                       const HostCapabilities& host) {
    std::vector<std::string> args;
    args.push_back(resolveQemuBinary(config));

    // VM name
    if (!config.vmName.empty()) {
        args.push_back("-name");
        args.push_back(config.vmName);
    }

    // Acceleration selection (never promise KVM if unavailable)
    bool useKvm = false;
    if (config.accelMode == AccelMode::KVM && host.kvmAccessible) {
        useKvm = true;
    } else if (config.accelMode == AccelMode::AUTO && host.kvmAccessible) {
        // KVM only applies when guest arch matches host arch
        bool sameArch = (config.arch == ArchType::X86_64 && host.hostArch == "x86_64") ||
                        (config.arch == ArchType::AARCH64 && host.hostArch == "aarch64");
        useKvm = sameArch;
    }

    // Machine & CPU
    if (config.arch == ArchType::X86_64) {
        args.push_back("-machine");
        args.push_back(config.bootMode == BootMode::UEFI ? "q35" : "pc");

        args.push_back("-accel");
        if (useKvm) {
            args.push_back("kvm");
            args.push_back("-cpu");
            args.push_back("host");
        } else {
            args.push_back("tcg,thread=multi,tb-size=" + std::to_string(config.tcgTbSizeMb));
            args.push_back("-cpu");
            args.push_back("qemu64,+ssse3,+sse4.1,+sse4.2,+popcnt");
        }
    } else {
        args.push_back("-machine");
        args.push_back("virt");

        args.push_back("-accel");
        if (useKvm) {
            args.push_back("kvm");
            args.push_back("-cpu");
            args.push_back("host");
        } else {
            args.push_back("tcg,thread=multi,tb-size=" + std::to_string(config.tcgTbSizeMb));
            args.push_back("-cpu");
            args.push_back("cortex-a72");
        }
    }

    // SMP & RAM
    args.push_back("-smp");
    args.push_back("cores=" + std::to_string(config.cpuCores) + ",threads=1,sockets=1");

    args.push_back("-m");
    args.push_back(std::to_string(config.ramMb) + "M");

    // BIOS / UEFI firmware
    if (!config.biosFirmwarePath.empty()) {
        if (config.bootMode == BootMode::UEFI) {
            args.push_back("-drive");
            args.push_back("if=pflash,format=raw,readonly=on,file=" +
                           escapeQemuOptionValue(config.biosFirmwarePath));
        } else {
            args.push_back("-bios");
            args.push_back(config.biosFirmwarePath);
        }
    }

    // Virtual Disks (IDE/AHCI for out-of-the-box Windows Setup compatibility)
    for (size_t i = 0; i < config.disks.size(); ++i) {
        const auto& disk = config.disks[i];
        std::ostringstream drv;
        drv << "file=" << escapeQemuOptionValue(disk.path)
            << ",format=" << formatDiskType(disk.format)
            << ",if=ide,index=" << i
            << ",cache=writeback";
        if (disk.readOnly) {
            drv << ",readonly=on";
        }
        args.push_back("-drive");
        args.push_back(drv.str());
    }

    // Bootable ISO (CD-ROM)
    if (!config.isoPath.empty()) {
        std::ostringstream cd;
        cd << "file=" << escapeQemuOptionValue(config.isoPath)
           << ",media=cdrom,readonly=on,if=ide,index=2";
        args.push_back("-drive");
        args.push_back(cd.str());
    }

    // Boot order
    if (config.arch == ArchType::X86_64) {
        args.push_back("-boot");
        args.push_back(config.bootFromIso ? "order=dc,menu=on" : "order=cd,menu=on");
    }

    // Display & VNC loopback output (for Android display-engine)
    args.push_back("-vga");
    args.push_back("std");
    args.push_back("-vnc");
    args.push_back(config.vncBindAddress + ":" + std::to_string(config.vncDisplay));

    // USB Input (tablet for absolute pointer / touchscreen accuracy)
    if (config.enableUsbTablet) {
        args.push_back("-usb");
        args.push_back("-device");
        args.push_back("usb-tablet");
        args.push_back("-device");
        args.push_back("usb-kbd");
    }

    // Networking (User-mode SLIRP, no root required; e1000 works natively in Windows)
    if (config.enableNetwork) {
        args.push_back("-netdev");
        args.push_back("user,id=net0");
        args.push_back("-device");
        args.push_back("e1000,netdev=net0");
    } else {
        args.push_back("-nic");
        args.push_back("none");
    }

    // Audio
    if (!config.enableAudio) {
        args.push_back("-audio");
        args.push_back("none");
    }

    // RTC localtime for Windows clock accuracy
    args.push_back("-rtc");
    args.push_back("base=localtime");

    // QMP control socket
    if (!config.qmpSocketPath.empty()) {
        args.push_back("-qmp");
        args.push_back("unix:" + escapeQemuOptionValue(config.qmpSocketPath) + ",server,nowait");
    }

    // Disable QEMU monitor on stdio so it never blocks
    args.push_back("-monitor");
    args.push_back("none");

    return args;
}

} // namespace windroid
