#pragma once

#include <string>

namespace windroid {

class QmpClient {
public:
    explicit QmpClient(std::string socketPath);
    ~QmpClient();

    QmpClient(const QmpClient&) = delete;
    QmpClient& operator=(const QmpClient&) = delete;

    bool connectAndHandshake(int timeoutMs = 3000);
    void disconnect();
    bool isConnected() const { return fd_ >= 0; }

    bool pauseVm();
    bool resumeVm();
    bool resetVm();
    bool powerdownVm();
    bool quitQemu();
    bool sendCtrlAltDel();
    bool sendKeyCombo(const std::string& qcode1, const std::string& qcode2 = "", const std::string& qcode3 = "");
    std::string queryStatus();

private:
    bool sendCommand(const std::string& jsonCmd, std::string& responseOut);
    bool readLine(std::string& lineOut, int timeoutMs);

    std::string socketPath_;
    int fd_ = -1;
};

} // namespace windroid
