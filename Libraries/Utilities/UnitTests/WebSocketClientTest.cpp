#include "NetworkTestCommon.h"

#include <Network/TCPListener.h>
#include <Network/WebSocketClient.h>

namespace ara {

using namespace nettest;

namespace {

template <typename F>
std::chrono::milliseconds measure(F&& f) {
    const auto start = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
}

}  // namespace

TEST(WebSocketClientTest, Defaults) {
    WebSocketClient ws;
    EXPECT_FALSE(ws.isInited());
}

TEST(WebSocketClientTest, InitWithoutUrlStopsImmediately) {
    WebSocketClient ws;
    ws.init();
    EXPECT_TRUE(ws.isInited());

    // the worker thread exits right away, so stop() must not run into the 5 s wait timeout
    EXPECT_LT(measure([&] { ws.stop(); }), 1000ms);
}

TEST(WebSocketClientTest, UnreachableServerStopsImmediately) {
    int port;
    {
        // get a port that is free once the listener is stopped
        ScopedListener<TCPListener> l;
        ASSERT_TRUE(l.StartListen(0, nullptr));
        port = l.port();
    }

    WebSocketClient ws;
    ws.setUrl("ws://127.0.0.1:" + std::to_string(port) + "/");
    ws.init();
    EXPECT_TRUE(ws.isInited());
    EXPECT_LT(measure([&] { ws.stop(); }), 1000ms);
}

TEST(WebSocketClientTest, SendAndRecvCbCanBeSetBeforeInit) {
    WebSocketClient ws;
    ws.setRecvCb([](nlohmann::json) {});
    EXPECT_NO_THROW(ws.send(nlohmann::json{{"a", 1}}));
}

}  // namespace ara
