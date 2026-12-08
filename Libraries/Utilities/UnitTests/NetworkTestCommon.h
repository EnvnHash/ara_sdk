#pragma once

#include <UtilityUnitTestCommon.h>
#include <Network/NetworkCommon.h>

#include <map>
#include <sstream>

namespace ara::nettest {

using namespace std::chrono_literals;

/// returns the local port a bound socket listens on (used together with port 0 = "pick a free port")
inline int boundPort(SOCKET s) {
    sockaddr_in sa{};
    socklen_t   len = sizeof(sa);
    if (getsockname(s, reinterpret_cast<sockaddr*>(&sa), &len) != 0) {
        return -1;
    }
    return ntohs(sa.sin_port);
}

/// Wraps a Cycler based listener: exposes the bound port and makes sure the detached cycle thread is stopped
/// before the object goes out of scope.
template <typename Base>
class ScopedListener : public Base {
public:
    ~ScopedListener() override {
        // the cycle thread may not have switched from "starting" to "running" yet
        for (int i = 0; i < 1000 && this->GetCycleState() == Cycler::CycleState::starting; ++i) {
            std::this_thread::sleep_for(1ms);
        }
        if (this->IsRunning()) {
            this->Stop();
        }
        // detached connection / cycle threads may still be leaving
        std::this_thread::sleep_for(50ms);
    }

    int port() const { return boundPort(this->m_Socket); }
};

inline bool sendAll(SOCKET s, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        const auto ret = send(s, data.data() + sent, static_cast<int>(data.size() - sent), 0);
        if (ret <= 0) {
            return false;
        }
        sent += static_cast<size_t>(ret);
    }
    return true;
}

/// reads until the peer closes the connection
inline std::string recvAll(SOCKET s) {
    std::string out;
    char        buf[1024];
    int         ret;
    while ((ret = static_cast<int>(recv(s, buf, sizeof(buf), 0))) > 0) {
        out.append(buf, static_cast<size_t>(ret));
    }
    return out;
}

/// connects to 127.0.0.1:port, returns INVALID_SOCKET on failure
inline SOCKET connectLocal(int port) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET) {
        return INVALID_SOCKET;
    }

    sockaddr_in sa{};
    sa.sin_family      = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sa.sin_port        = htons(static_cast<uint16_t>(port));

    if (connect(s, reinterpret_cast<sockaddr*>(&sa), sizeof(sa)) == SOCKET_ERROR) {
        closesocket(s);
        return INVALID_SOCKET;
    }
    return s;
}

/// sends a raw request and returns everything the server sends back until it closes the connection
inline std::string rawRequest(int port, const std::string& request) {
    const auto s = connectLocal(port);
    if (s == INVALID_SOCKET) {
        return {};
    }
    sendAll(s, request);
    auto resp = recvAll(s);
    closesocket(s);
    return resp;
}

/// minimal HTTP request reader: request line, headers and Content-Length body
struct HttpRequest {
    std::string                        method;
    std::string                        path;
    std::map<std::string, std::string> headers;
    std::string                        body;
};

inline HttpRequest readHttpRequest(SOCKET s) {
    HttpRequest req;
    std::string data;
    char        ch;

    while (data.find("\r\n\r\n") == std::string::npos && recv(s, &ch, 1, 0) == 1) {
        data += ch;
    }

    std::istringstream is(data);
    std::string        line;
    std::getline(is, line);
    std::istringstream rl(line);
    rl >> req.method >> req.path;

    while (std::getline(is, line) && line != "\r") {
        if (auto p = line.find(": "); p != std::string::npos) {
            auto val = line.substr(p + 2);
            if (!val.empty() && val.back() == '\r') {
                val.pop_back();
            }
            req.headers[line.substr(0, p)] = val;
        }
    }

    if (auto it = req.headers.find("Content-Length"); it != req.headers.end()) {
        auto len = static_cast<size_t>(std::stoul(it->second));
        req.body.resize(len);
        size_t got = 0;
        while (got < len) {
            const auto ret = recv(s, req.body.data() + got, static_cast<int>(len - got), 0);
            if (ret <= 0) {
                break;
            }
            got += static_cast<size_t>(ret);
        }
        req.body.resize(got);
    }

    return req;
}

inline void sendHttpResponse(SOCKET s, int code, const std::string& body,
                             const std::string& contentType = "application/json") {
    std::string r = "HTTP/1.1 " + std::to_string(code) + (code == 200 ? " OK" : " Error") + "\r\n";
    r += "Content-Type: " + contentType + "\r\n";
    r += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    r += "Connection: close\r\n\r\n";
    r += body;
    sendAll(s, r);
}

inline bool waitFor(const std::function<bool()>& pred, std::chrono::milliseconds timeout = 3000ms) {
    const auto end = std::chrono::steady_clock::now() + timeout;
    while (!pred()) {
        if (std::chrono::steady_clock::now() > end) {
            return false;
        }
        std::this_thread::sleep_for(1ms);
    }
    return true;
}

}  // namespace ara::nettest
