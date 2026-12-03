#include "host_detector.hpp"

#include <fcntl.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

namespace windroid {

namespace {

void parseMemInfo(uint64_t& totalMb, uint64_t& availMb) {
    totalMb = 0;
    availMb = 0;
    std::ifstream file("/proc/meminfo");
    if (!file.is_open()) {
        return;
    }

    std::string line;
    uint64_t memFreeKb = 0;
    uint64_t buffersKb = 0;
    uint64_t cachedKb = 0;
    bool hasMemAvailable = false;

    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string key;
        uint64_t valueKb = 0;
        std::string unit;
        if (!(iss >> key >> valueKb)) {
            continue;
        }
        if (key == "MemTotal:") {
            totalMb = valueKb / 1024;
        } else if (key == "MemAvailable:") {
            availMb = valueKb / 1024;
            hasMemAvailable = true;
        } else if (key == "MemFree:") {
            memFreeKb = valueKb;
        } else if (key == "Buffers:") {
            buffersKb = valueKb;
        } else if (key == "Cached:") {
            cachedKb = valueKb;
        }
    }

    if (!hasMemAvailable) {
        availMb = (memFreeKb + buffersKb + cachedKb) / 1024;
    }
}

} // namespace

HostCapabilities HostDetector::detect() {
    HostCapabilities caps;

    struct utsname uts{};
    if (uname(&uts) == 0) {
        caps.hostArch = uts.machine;
    } else {
        caps.hostArch = "unknown";
    }

    long nprocs = sysconf(_SC_NPROCESSORS_ONLN);
    caps.cpuCores = (nprocs > 0) ? static_cast<uint32_t>(nprocs) : 1;

    parseMemInfo(caps.totalRamMb, caps.availableRamMb);

    // Conservative Android-safe VM RAM recommendation:
    // On devices with <= 4 GB RAM, keep VM <= 1536 MB (ideally 1024 MB) to avoid Android LMKD kills.
    if (caps.totalRamMb > 0) {
        if (caps.totalRamMb <= 4096) {
            caps.recommendedMaxVmRamMb = std::min<uint64_t>(1536, std::max<uint64_t>(512, caps.totalRamMb / 3));
        } else if (caps.totalRamMb <= 8192) {
            caps.recommendedMaxVmRamMb = std::min<uint64_t>(3072, caps.totalRamMb / 2);
        } else {
            caps.recommendedMaxVmRamMb = std::min<uint64_t>(6144, (caps.totalRamMb * 60) / 100);
        }
    }

    // Check /dev/kvm without requiring root
    if (access("/dev/kvm", F_OK) == 0) {
        caps.kvmAvailable = true;
        if (access("/dev/kvm", R_OK | W_OK) == 0) {
            caps.kvmAccessible = true;
            caps.kvmDiagnostic = "/dev/kvm present and accessible.";
        } else {
            caps.kvmAccessible = false;
            caps.kvmDiagnostic = "/dev/kvm exists but is not readable/writable by app user; falling back to TCG.";
        }
    } else {
        caps.kvmAvailable = false;
        caps.kvmAccessible = false;
        caps.kvmDiagnostic = "/dev/kvm not present on this kernel/device; using TCG software emulation.";
    }

    return caps;
}

bool HostDetector::validateVmConfig(const VmConfig& config,
                                    const HostCapabilities& host,
                                    std::string& outWarningOrError,
                                    bool& outIsFatal) {
    outIsFatal = false;
    outWarningOrError.clear();

    if (config.ramMb < 128) {
        outIsFatal = true;
        outWarningOrError = "VM RAM must be at least 128 MB.";
        return false;
    }

    if (config.cpuCores == 0 || config.cpuCores > 16) {
        outIsFatal = true;
        outWarningOrError = "CPU core count must be between 1 and 16.";
        return false;
    }

    if (config.disks.empty() && config.isoPath.empty()) {
        outIsFatal = true;
        outWarningOrError = "At least one virtual disk or bootable ISO image must be configured.";
        return false;
    }

    if (config.accelMode == AccelMode::KVM && !host.kvmAccessible) {
        outIsFatal = true;
        outWarningOrError = "KVM acceleration was explicitly requested, but " + host.kvmDiagnostic;
        return false;
    }

    if (host.totalRamMb > 0 && config.ramMb > host.recommendedMaxVmRamMb) {
        outIsFatal = false;
        outWarningOrError = "Warning: Configured VM RAM (" + std::to_string(config.ramMb) +
                            " MB) exceeds recommended safe limit (" +
                            std::to_string(host.recommendedMaxVmRamMb) +
                            " MB) for this device (" + std::to_string(host.totalRamMb) +
                            " MB total). Android may terminate the app under memory pressure.";
        return true;
    }

    return true;
}

} // namespace windroid
