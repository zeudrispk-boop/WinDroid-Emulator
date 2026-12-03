#include "qmp_client.hpp"

#include <errno.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstring>
#include <sstream>

namespace windroid {

QmpClient::QmpClient(std::string socketPath) : socketPath_(std::move(socketPath)) {}

QmpClient::~QmpClient() {
    disconnect();
}

void QmpClient::disconnect() {
    if (fd_ >= 0) {
        close(fd_);
        fd_ = -1;
    }
}

bool QmpClient::connectAndHandshake(int timeoutMs) {
    disconnect();

    if (socketPath_.empty() || socketPath_.size() >= sizeof(sockaddr_un::sun_path)) {
        return false;
    }

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        return false;
    }

    struct timeval tv{};
    tv.tv_sec = timeoutMs / 1000;
    tv.tv_usec = (timeoutMs % 1000) * 1000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::strncpy(addr.sun_path, socketPath_.c_str(), sizeof(addr.sun_path) - 1);

    if (connect(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) != 0) {
        close(fd);
        return false;
    }

    fd_ = fd;

    // 1. Read QMP greeting banner
    std::string greeting;
    if (!readLine(greeting, timeoutMs) || greeting.find("QMP") == std::string::npos) {
        disconnect();
        return false;
    }

    // 2. Negotiate capabilities
    std::string resp;
    if (!sendCommand(R"({"execute":"qmp_capabilities"})", resp)) {
        disconnect();
        return false;
    }

    return resp.find("\"return\"") != std::string::npos;
}

bool QmpClient::readLine(std::string& lineOut, int timeoutMs) {
    lineOut.clear();
    if (fd_ < 0) return false;

    struct pollfd pfd{};
    pfd.fd = fd_;
    pfd.events = POLLIN;

    char ch = 0;
    while (true) {
        int pr = poll(&pfd, 1, timeoutMs);
        if (pr <= 0) {
            return false;
        }
        ssize_t n = recv(fd_, &ch, 1, 0);
        if (n <= 0) {
            return false;
        }
        if (ch == '\n') {
            return true;
        }
        if (ch != '\r') {
            lineOut.push_back(ch);
        }
        if (lineOut.size() > 65536) {
            return false;
        }
    }
}

bool QmpClient::sendCommand(const std::string& jsonCmd, std::string& responseOut) {
    if (fd_ < 0) return false;

    std::string payload = jsonCmd + "\r\n";
    size_t sent = 0;
    while (sent < payload.size()) {
        ssize_t n = send(fd_, payload.data() + sent, payload.size() - sent, 0);
        if (n <= 0) {
            if (errno == EINTR) continue;
            return false;
        }
        sent += static_cast<size_t>(n);
    }

    // Read lines until we get a "return" or "error" (skipping async "event" lines)
    for (int attempts = 0; attempts < 16; ++attempts) {
        std::string line;
        if (!readLine(line, 3000)) {
            return false;
        }
        if (line.find("\"return\"") != std::string::npos ||
            line.find("\"error\"") != std::string::npos) {
            responseOut = std::move(line);
            return responseOut.find("\"return\"") != std::string::npos;
        }
    }
    return false;
}

bool QmpClient::pauseVm() {
    std::string resp;
    return sendCommand(R"({"execute":"stop"})", resp);
}

bool QmpClient::resumeVm() {
    std::string resp;
    return sendCommand(R"({"execute":"cont"})", resp);
}

bool QmpClient::resetVm() {
    std::string resp;
    return sendCommand(R"({"execute":"system_reset"})", resp);
}

bool QmpClient::powerdownVm() {
    std::string resp;
    return sendCommand(R"({"execute":"system_powerdown"})", resp);
}

bool QmpClient::quitQemu() {
    std::string resp;
    return sendCommand(R"({"execute":"quit"})", resp);
}

bool QmpClient::sendKeyCombo(const std::string& qcode1,
                             const std::string& qcode2,
                             const std::string& qcode3) {
    if (qcode1.empty()) return false;
    std::ostringstream oss;
    oss << R"({"execute":"send-key","arguments":{"keys":[)";
    oss << R"({"type":"qcode","data":")" << qcode1 << R"("})";
    if (!qcode2.empty()) {
        oss << R"(,{"type":"qcode","data":")" << qcode2 << R"("})";
    }
    if (!qcode3.empty()) {
        oss << R"(,{"type":"qcode","data":")" << qcode3 << R"("})";
    }
    oss << "]}}";
    std::string resp;
    return sendCommand(oss.str(), resp);
}

bool QmpClient::sendCtrlAltDel() {
    return sendKeyCombo("ctrl", "alt", "delete");
}

std::string QmpClient::queryStatus() {
    std::string resp;
    if (!sendCommand(R"({"execute":"query-status"})", resp)) {
        return "unknown";
    }
    return resp;
}

} // namespace windroid
