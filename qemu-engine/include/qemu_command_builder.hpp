#pragma once

#include "windroid_types.hpp"

#include <string>
#include <vector>

namespace windroid {

class QemuCommandBuilder {
public:
    static std::string resolveQemuBinary(const VmConfig& config);
    static std::vector<std::string> buildArgs(const VmConfig& config, const HostCapabilities& host);
    static std::string formatDiskType(DiskFormat fmt);
};

} // namespace windroid
