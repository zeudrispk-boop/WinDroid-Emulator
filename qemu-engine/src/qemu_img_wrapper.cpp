#include "qemu_img_wrapper.hpp"
#include "qemu_command_builder.hpp"

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <string>
#include <vector>

namespace windroid {

std::string QemuImgWrapper::resolveQemuImgBinary() {
    const char* termuxBin = "/data/data/com.termux/files/usr/bin/qemu-img";
    if (access(termuxBin, X_OK) == 0) {
        return termuxBin;
    }
    return "qemu-img";
}

EngineResult QemuImgWrapper::createDisk(const std::string& qemuImgBin,
                                        const std::string& outputPath,
                                        uint64_t sizeGb,
                                        DiskFormat format) {
    EngineResult res;
    if (outputPath.empty() || sizeGb == 0 || sizeGb > 2048) {
        res.ok = false;
        res.errorCode = -1;
        res.message = "Invalid disk path or size (must be 1..2048 GB).";
        return res;
    }

    std::string bin = qemuImgBin.empty() ? resolveQemuImgBinary() : qemuImgBin;
    std::string fmtStr = QemuCommandBuilder::formatDiskType(format);
    std::string sizeStr = std::to_string(sizeGb) + "G";

    pid_t pid = fork();
    if (pid < 0) {
        res.ok = false;
        res.errorCode = -2;
        res.message = "fork() failed while launching qemu-img.";
        return res;
    }

    if (pid == 0) {
        std::vector<const char*> argv = {
            bin.c_str(),
            "create",
            "-f",
            fmtStr.c_str(),
            outputPath.c_str(),
            sizeStr.c_str(),
            nullptr
        };
        execvp(bin.c_str(), const_cast<char* const*>(argv.data()));
        _exit(127);
    }

    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        res.ok = false;
        res.errorCode = -3;
        res.message = "waitpid() failed for qemu-img.";
        return res;
    }

    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        res.ok = true;
        res.errorCode = 0;
        res.message = "Virtual disk created successfully: " + outputPath;
    } else {
        res.ok = false;
        res.errorCode = WIFEXITED(status) ? WEXITSTATUS(status) : -4;
        res.message = "qemu-img exited with error code " + std::to_string(res.errorCode);
    }
    return res;
}

} // namespace windroid
