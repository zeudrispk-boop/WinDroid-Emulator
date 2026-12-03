#include "emulator_engine.hpp"
#include "host_detector.hpp"
#include "qmp_client.hpp"
#include "qemu_command_builder.hpp"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <vector>

namespace windroid {

EmulatorEngine::EmulatorEngine() = default;

EmulatorEngine::~EmulatorEngine() {
    forceStopVm();
    if (monitorThread_.joinable()) {
        monitorThread_.join();
    }
}

HostCapabilities EmulatorEngine::getHostCapabilities() const {
    return HostDetector::detect();
}

void EmulatorEngine::setStateCallback(StateCallback cb) {
    std::lock_guard<std::mutex> lock(cbMu_);
    stateCb_ = std::move(cb);
}

void EmulatorEngine::setLogCallback(LogCallback cb) {
    std::lock_guard<std::mutex> lock(cbMu_);
    logCb_ = std::move(cb);
}

void EmulatorEngine::setState(VmState s, const std::string& msg) {
    state_.store(s);
    std::lock_guard<std::mutex> lock(cbMu_);
    if (stateCb_) {
        stateCb_(s, msg);
    }
}

void EmulatorEngine::emitLog(const std::string& line) {
    std::lock_guard<std::mutex> lock(cbMu_);
    if (logCb_) {
        logCb_(line);
    }
}

EngineResult EmulatorEngine::startVm(const VmConfig& config) {
    std::lock_guard<std::mutex> lock(mu_);
    EngineResult res;

    if (state_.load() == VmState::RUNNING || state_.load() == VmState::STARTING ||
        state_.load() == VmState::PAUSED) {
        res.ok = false;
        res.errorCode = -1;
        res.message = "VM is already active.";
        return res;
    }

    if (monitorThread_.joinable()) {
        monitorThread_.join();
    }

    HostCapabilities host = HostDetector::detect();
    std::string diagMsg;
    bool isFatal = false;
    if (!HostDetector::validateVmConfig(config, host, diagMsg, isFatal) && isFatal) {
        res.ok = false;
        res.errorCode = -2;
        res.message = diagMsg;
        setState(VmState::ERROR, diagMsg);
        return res;
    }
    if (!diagMsg.empty()) {
        emitLog(diagMsg);
    }

    activeConfig_ = config;
    if (!activeConfig_.qmpSocketPath.empty()) {
        unlink(activeConfig_.qmpSocketPath.c_str());
    }

    std::vector<std::string> args = QemuCommandBuilder::buildArgs(activeConfig_, host);
    if (args.empty()) {
        res.ok = false;
        res.errorCode = -3;
        res.message = "Failed to construct QEMU command arguments.";
        return res;
    }

    // Log the exact command for diagnostics
    {
        std::string cmdLog = "Launching QEMU:";
        for (const auto& a : args) {
            cmdLog += " " + a;
        }
        emitLog(cmdLog);
    }

    int pipefd[2];
    if (pipe(pipefd) != 0) {
        res.ok = false;
        res.errorCode = -4;
        res.message = "pipe() failed.";
        return res;
    }

    setState(VmState::STARTING, "Starting QEMU...");

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        res.ok = false;
        res.errorCode = -5;
        res.message = "fork() failed.";
        setState(VmState::ERROR, res.message);
        return res;
    }

    if (pid == 0) {
        // Child process
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[1]);

        std::vector<char*> cArgs;
        cArgs.reserve(args.size() + 1);
        for (auto& s : args) {
            cArgs.push_back(const_cast<char*>(s.c_str()));
        }
        cArgs.push_back(nullptr);

        execvp(cArgs[0], cArgs.data());
        _exit(127);
    }

    // Parent process
    close(pipefd[1]);
    fcntl(pipefd[0], F_SETFL, O_NONBLOCK);
    childPid_.store(pid);
    stopMonitor_.store(false);
    setState(VmState::RUNNING, "QEMU process started (PID " + std::to_string(pid) + ").");

    monitorThread_ = std::thread(&EmulatorEngine::monitorLoop, this, pipefd[0]);

    res.ok = true;
    res.errorCode = 0;
    res.message = "VM started.";
    return res;
}

void EmulatorEngine::monitorLoop(int stderrReadFd) {
    char buf[1024];
    std::string pending;

    while (!stopMonitor_.load()) {
        // Drain QEMU stdout/stderr
        ssize_t n = read(stderrReadFd, buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            pending.append(buf);
            size_t pos = 0;
            while ((pos = pending.find('\n')) != std::string::npos) {
                std::string line = pending.substr(0, pos);
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                emitLog("[QEMU] " + line);
                pending.erase(0, pos + 1);
            }
        }

        int pid = childPid_.load();
        if (pid > 0) {
            int status = 0;
            pid_t w = waitpid(pid, &status, WNOHANG);
            if (w == pid) {
                childPid_.store(-1);
                if (WIFEXITED(status)) {
                    int code = WEXITSTATUS(status);
                    if (code == 0 || state_.load() == VmState::STOPPING) {
                        setState(VmState::STOPPED, "VM stopped cleanly (exit code " + std::to_string(code) + ").");
                    } else {
                        setState(VmState::ERROR, "QEMU exited unexpectedly with code " + std::to_string(code) + ".");
                    }
                } else if (WIFSIGNALED(status)) {
                    int sig = WTERMSIG(status);
                    if (state_.load() == VmState::STOPPING) {
                        setState(VmState::STOPPED, "VM terminated.");
                    } else {
                        setState(VmState::ERROR, "QEMU killed by signal " + std::to_string(sig) + ".");
                    }
                }
                break;
            }
        } else {
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    if (!pending.empty()) {
        emitLog("[QEMU] " + pending);
    }
    close(stderrReadFd);
}

EngineResult EmulatorEngine::pauseVm() {
    EngineResult res;
    if (activeConfig_.qmpSocketPath.empty()) {
        res.message = "QMP socket not configured.";
        return res;
    }
    QmpClient qmp(activeConfig_.qmpSocketPath);
    if (!qmp.connectAndHandshake() || !qmp.pauseVm()) {
        res.ok = false;
        res.errorCode = -1;
        res.message = "Failed to pause VM via QMP.";
        return res;
    }
    setState(VmState::PAUSED, "VM paused.");
    res.ok = true;
    res.message = "VM paused.";
    return res;
}

EngineResult EmulatorEngine::resumeVm() {
    EngineResult res;
    if (activeConfig_.qmpSocketPath.empty()) {
        res.message = "QMP socket not configured.";
        return res;
    }
    QmpClient qmp(activeConfig_.qmpSocketPath);
    if (!qmp.connectAndHandshake() || !qmp.resumeVm()) {
        res.ok = false;
        res.errorCode = -1;
        res.message = "Failed to resume VM via QMP.";
        return res;
    }
    setState(VmState::RUNNING, "VM resumed.");
    res.ok = true;
    res.message = "VM resumed.";
    return res;
}

EngineResult EmulatorEngine::resetVm() {
    EngineResult res;
    if (activeConfig_.qmpSocketPath.empty()) {
        res.message = "QMP socket not configured.";
        return res;
    }
    QmpClient qmp(activeConfig_.qmpSocketPath);
    if (!qmp.connectAndHandshake() || !qmp.resetVm()) {
        res.ok = false;
        res.errorCode = -1;
        res.message = "Failed to reset VM via QMP.";
        return res;
    }
    setState(VmState::RUNNING, "VM reset.");
    res.ok = true;
    res.message = "VM reset.";
    return res;
}

EngineResult EmulatorEngine::powerdownVm() {
    EngineResult res;
    if (activeConfig_.qmpSocketPath.empty()) {
        return forceStopVm();
    }
    setState(VmState::STOPPING, "Sending ACPI powerdown...");
    QmpClient qmp(activeConfig_.qmpSocketPath);
    if (!qmp.connectAndHandshake() || !qmp.powerdownVm()) {
        res.ok = false;
        res.errorCode = -1;
        res.message = "ACPI powerdown via QMP failed; you can force stop.";
        return res;
    }
    res.ok = true;
    res.message = "ACPI powerdown signal sent.";
    return res;
}

EngineResult EmulatorEngine::forceStopVm() {
    EngineResult res;
    int pid = childPid_.load();
    if (pid <= 0) {
        setState(VmState::STOPPED, "VM is not running.");
        res.ok = true;
        res.message = "VM already stopped.";
        return res;
    }

    setState(VmState::STOPPING, "Force stopping QEMU...");

    if (!activeConfig_.qmpSocketPath.empty()) {
        QmpClient qmp(activeConfig_.qmpSocketPath);
        if (qmp.connectAndHandshake(1000)) {
            qmp.quitQemu();
        }
    }

    // Give QEMU up to 1.5s to exit gracefully before SIGTERM/SIGKILL
    for (int i = 0; i < 15; ++i) {
        if (childPid_.load() <= 0) {
            res.ok = true;
            res.message = "VM stopped.";
            return res;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    pid = childPid_.load();
    if (pid > 0) {
        kill(pid, SIGTERM);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        if (childPid_.load() > 0) {
            kill(pid, SIGKILL);
        }
    }

    res.ok = true;
    res.message = "VM force stopped.";
    return res;
}

EngineResult EmulatorEngine::sendCtrlAltDel() {
    EngineResult res;
    if (activeConfig_.qmpSocketPath.empty()) {
        res.message = "QMP socket not configured.";
        return res;
    }
    QmpClient qmp(activeConfig_.qmpSocketPath);
    if (!qmp.connectAndHandshake() || !qmp.sendCtrlAltDel()) {
        res.ok = false;
        res.errorCode = -1;
        res.message = "Failed to send Ctrl+Alt+Del via QMP.";
        return res;
    }
    res.ok = true;
    res.message = "Ctrl+Alt+Del sent.";
    return res;
}

} // namespace windroid
