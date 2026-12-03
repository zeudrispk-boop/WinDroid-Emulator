#pragma once

#include "windroid_types.hpp"
#include <cstdint>
#include <string>

namespace windroid {

class QemuImgWrapper {
public:
    static EngineResult createDisk(const std::string& qemuImgBin,
                                   const std::string& outputPath,
                                   uint64_t sizeGb,
                                   DiskFormat format);

    static std::string resolveQemuImgBinary();
};

} // namespace windroid
