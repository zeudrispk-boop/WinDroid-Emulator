#include "emulator_engine.hpp"
#include "host_detector.hpp"
#include "qemu_command_builder.hpp"
#include "qemu_img_wrapper.hpp"

#include <iostream>
#include <string>

int main(int argc, char** argv) {
    using namespace windroid;

    std::cout << "=== WinDroid Native Engine Diagnostic ===" << std::endl;
    HostCapabilities host = HostDetector::detect();
    std::cout << "Host Arch           : " << host.hostArch << "\n"
              << "CPU Cores           : " << host.cpuCores << "\n"
              << "Total RAM (MB)      : " << host.totalRamMb << "\n"
              << "Available RAM (MB)  : " << host.availableRamMb << "\n"
              << "Safe Max VM RAM (MB): " << host.recommendedMaxVmRamMb << "\n"
              << "KVM Available       : " << (host.kvmAvailable ? "yes" : "no") << "\n"
              << "KVM Accessible      : " << (host.kvmAccessible ? "yes" : "no") << "\n"
              << "KVM Diagnostic      : " << host.kvmDiagnostic << "\n"
              << std::endl;

    VmConfig cfg;
    cfg.vmId = "test-vm";
    cfg.vmName = "WinDroid-Test";
    cfg.ramMb = static_cast<uint32_t>(host.recommendedMaxVmRamMb > 0 ? host.recommendedMaxVmRamMb : 1024);
    cfg.cpuCores = host.cpuCores >= 4 ? 2 : 1;
    cfg.qmpSocketPath = std::string(getenv("TMPDIR") ? getenv("TMPDIR") : "/data/data/com.termux/files/usr/tmp") + "/windroid_test_qmp.sock";

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--iso" && i + 1 < argc) {
            cfg.isoPath = argv[++i];
        } else if (arg == "--disk" && i + 1 < argc) {
            VirtualDisk d;
            d.path = argv[++i];
            d.format = DiskFormat::QCOW2;
            cfg.disks.push_back(d);
        } else if (arg == "--ram" && i + 1 < argc) {
            cfg.ramMb = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--uefi") {
            cfg.bootMode = BootMode::UEFI;
        }
    }

    if (cfg.disks.empty() && cfg.isoPath.empty()) {
        VirtualDisk dummy;
        dummy.path = "/tmp/windroid_sample.qcow2";
        cfg.disks.push_back(dummy);
        std::cout << "[Dry-Run] Sample QEMU command line:\n";
        auto args = QemuCommandBuilder::buildArgs(cfg, host);
        for (const auto& a : args) {
            std::cout << a << " ";
        }
        std::cout << "\n\nTip: Run with --iso <path.iso> --disk <path.qcow2> to boot a real VM." << std::endl;
        return 0;
    }

    EmulatorEngine engine;
    engine.setLogCallback([](const std::string& line) {
        std::cout << line << std::endl;
    });
    engine.setStateCallback([](VmState st, const std::string& msg) {
        std::cout << "[STATE " << static_cast<int>(st) << "] " << msg << std::endl;
    });

    EngineResult res = engine.startVm(cfg);
    if (!res.ok) {
        std::cerr << "Failed to start VM: " << res.message << std::endl;
        return 1;
    }

    std::cout << "VM running on VNC 127.0.0.1:" << (5900 + cfg.vncDisplay)
              << ". Press ENTER to send ACPI powerdown..." << std::endl;
    std::cin.get();

    engine.powerdownVm();
    std::this_thread::sleep_for(std::chrono::seconds(2));
    engine.forceStopVm();
    return 0;
}
