#pragma once

#include "windroid_types.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace windroid {

using StateCallback = std::function<void(VmState newState, const std::string& message)>;
using LogCallback = std::function<void(const std::string& line)>;

class EmulatorEngine {
public:
    EmulatorEngine();
    ~EmulatorEngine();

    EmulatorEngine(const EmulatorEngine&) = delete;
    EmulatorEngine& operator=(const EmulatorEngine&) = delete;

    HostCapabilities getHostCapabilities() const;

    EngineResult startVm(const VmConfig& config);
    EngineResult pauseVm();
    EngineResult resumeVm();
    EngineResult resetVm();
    EngineResult powerdownVm();
    EngineResult forceStopVm();
    EngineResult sendCtrlAltDel();

    VmState getState() const { return state_.load(); }
    int getPid() const { return childPid_.load(); }

    void setStateCallback(StateCallback cb);
    void setLogCallback(LogCallback cb);

private:
    void monitorLoop(int stderrReadFd);
    void setState(VmState s, const std::string& msg);
    void emitLog(const std::string& line);

    std::atomic<VmState> state_{VmState::STOPPED};
    std::atomic<int> childPid_{-1};
    std::atomic<bool> stopMonitor_{false};

    VmConfig activeConfig_;
    std::mutex mu_;
    std::thread monitorThread_;

    std::mutex cbMu_;
    StateCallback stateCb_;
    LogCallback logCb_;
};

} // namespace windroid
