#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace windroid {

enum class ArchType {
    X86_64 = 0,
    AARCH64 = 1
};

enum class BootMode {
    BIOS = 0,   // SeaBIOS (Legacy MBR - ideal for Win7/Tiny10/XP)
    UEFI = 1    // OVMF / AAVMF (GPT - required for Win11)
};

enum class AccelMode {
    AUTO = 0,
    KVM = 1,
    TCG = 2
};

enum class DiskFormat {
    QCOW2 = 0,
    RAW_IMG = 1,
    VHD = 2
};

enum class VmState {
    STOPPED = 0,
    STARTING = 1,
    RUNNING = 2,
    PAUSED = 3,
    STOPPING = 4,
    ERROR = 5
};

struct HostCapabilities {
    std::string hostArch;
    uint32_t cpuCores = 1;
    uint64_t totalRamMb = 0;
    uint64_t availableRamMb = 0;
    uint64_t recommendedMaxVmRamMb = 1024;
    bool kvmAvailable = false;
    bool kvmAccessible = false;
    std::string kvmDiagnostic;
};

struct VirtualDisk {
    std::string path;
    DiskFormat format = DiskFormat::QCOW2;
    bool readOnly = false;
};

struct VmConfig {
    std::string vmId;
    std::string vmName;
    ArchType arch = ArchType::X86_64;
    BootMode bootMode = BootMode::BIOS;
    AccelMode accelMode = AccelMode::AUTO;

    uint32_t cpuCores = 2;
    uint32_t ramMb = 1024;
    uint32_t tcgTbSizeMb = 64; // Translation block cache size (tuned for low-RAM Android)

    uint32_t displayWidth = 1024;
    uint32_t displayHeight = 768;

    std::string isoPath;
    bool bootFromIso = true;
    std::vector<VirtualDisk> disks;

    std::string biosFirmwarePath;  // Optional custom BIOS/OVMF path
    std::string qmpSocketPath;     // Unix domain socket for QMP
    std::string vncBindAddress = "127.0.0.1";
    int vncDisplay = 1;            // Port 5900 + vncDisplay (5901)

    bool enableUsbTablet = true;   // Absolute pointer for touch/mouse sync
    bool enableAudio = false;      // Disabled by default on low-RAM TCG to save CPU
    bool enableNetwork = true;     // User-mode SLIRP networking (no root required)

    std::string qemuBinaryOverride; // Optional explicit path to qemu-system-*
};

struct EngineResult {
    bool ok = false;
    int errorCode = 0;
    std::string message;
};

} // namespace windroid
