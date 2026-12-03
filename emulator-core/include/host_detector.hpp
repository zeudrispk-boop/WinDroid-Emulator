#pragma once

#include "windroid_types.hpp"

namespace windroid {

class HostDetector {
public:
    static HostCapabilities detect();
    static bool validateVmConfig(const VmConfig& config, const HostCapabilities& host, std::string& outWarningOrError, bool& outIsFatal);
};

} // namespace windroid
