#include "NetworkTestCommon.h"

#include <Network/TCPLineCmdListener.h>
#include <Network/TCPLineCmdRequest.h>
#include <Network/TCPListener.h>

using namespace std;

namespace ara {

using namespace nettest;

namespace {

/// reads a single "\r\n"-terminated line from a socket
std::string readLine(SOCKET s) {
    std::string line;
    char        ch;
    while (recv(s, &ch, 1, 0) == 1) {
        line += ch;
        if (line.size() >= 2 && line.compare(line.size() - 2, 2, "\r\n") == 0) {
            line.resize(line.size() - 2);
            break;
        }
    }
    return line;
}

}  // namespace

// ------------------------------------------------------------------ TCPListener

TEST(TCPListenerTest, RejectsNegativePort) {
    ScopedListener<TCPListener> l;
    EXPECT_FALSE(l.StartListen(-1, nullptr));
    EXPECT_FALSE(l.IsRunning());
}

TEST(TCPListenerTest, AcceptsConnectionAndCallsCallback) {
    ScopedListener<TCPListener> l;
    std::atomic<bool>           connected{false};
    std::string                 fromAddr;

    ASSERT_TRUE(l.StartListen(0, [&](SOCKET s, sockaddr_in* sa) {
        fromAddr = inet_ntoa(sa->sin_addr);
        auto line = readLine(s);
        sendAll(s, "echo:" + line);
        connected = true;
    }));
    ASSERT_TRUE(waitFor([&] { return l.IsRunning(); }));

    const auto port = l.port();
    ASSERT_GT(port, 0);

    EXPECT_EQ(rawRequest(port, "hello\r\n"), "echo:hello");
    EXPECT_TRUE(connected);
    EXPECT_EQ(fromAddr, "127.0.0.1");
}

TEST(TCPListenerTest, SecondStartListenFails) {
    ScopedListener<TCPListener> l;
    ASSERT_TRUE(l.StartListen(0, nullptr));
    EXPECT_FALSE(l.StartListen(0, nullptr));
}

TEST(TCPListenerTest, HandlesMultipleConnections) {
    ScopedListener<TCPListener> l;
    std::atomic<int>            count{0};

    ASSERT_TRUE(l.StartListen(0, [&](SOCKET s, sockaddr_in*) {
        auto line = readLine(s);
        sendAll(s, line);
        ++count;
    }));
    ASSERT_TRUE(waitFor([&] { return l.IsRunning(); }));
    const auto port = l.port();

    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(rawRequest(port, "msg" + std::to_string(i) + "\r\n"), "msg" + std::to_string(i));
    }
    EXPECT_TRUE(waitFor([&] { return count == 5; }));
}

TEST(TCPListenerTest, StopFinishesCycle) {
    ScopedListener<TCPListener> l;
    ASSERT_TRUE(l.StartListen(0, nullptr));
    ASSERT_TRUE(waitFor([&] { return l.IsRunning(); }));

    EXPECT_TRUE(l.Stop());
    EXPECT_TRUE(waitFor([&] { return l.GetCycleState() == Cycler::CycleState::finished; }));
}

TEST(TCPListenerTest, CanRestartAfterStop) {
    ScopedListener<TCPListener> l;
    for (int i = 0; i < 3; ++i) {
        ASSERT_TRUE(l.StartListen(0, [](SOCKET s, sockaddr_in*) { sendAll(s, "hi"); }));
        ASSERT_TRUE(waitFor([&] { return l.IsRunning(); }));
        EXPECT_EQ(rawRequest(l.port(), "x\r\n"), "hi");
        ASSERT_TRUE(l.Stop());
        ASSERT_TRUE(waitFor([&] { return l.GetCycleState() == Cycler::CycleState::finished; }));
    }
}

// ------------------------------------------------------------------ TCPLineCmdRequest

TEST(TCPLineCmdRequestTest, SendsCommandAndReceivesReply) {
    ScopedListener<TCPListener> l;
    ASSERT_TRUE(l.StartListen(0, [](SOCKET s, sockaddr_in*) {
        auto line = readLine(s);
        sendAll(s, "reply:" + line);
    }));
    ASSERT_TRUE(waitFor([&] { return l.IsRunning(); }));

    const std::string ip = "127.0.0.1";
    EXPECT_EQ(TCPLineCmdRequest(ip, l.port(), "ping"), "reply:ping");

    std::vector<uint8_t> dest;
    EXPECT_TRUE(TCPLineCmdRequest(dest, ip, l.port(), "bytes"));
    EXPECT_EQ(std::string(dest.begin(), dest.end()), "reply:bytes");
}

TEST(TCPLineCmdRequestTest, EmptyCommandFails) {
    std::vector<uint8_t> dest;
    EXPECT_FALSE(TCPLineCmdRequest(dest, "127.0.0.1", 1, ""));
    EXPECT_TRUE(dest.empty());
}

TEST(TCPLineCmdRequestTest, ConnectionRefusedFails) {
    int port;
    {
        // get a port that is free once the listener is stopped
        ScopedListener<TCPListener> l;
        ASSERT_TRUE(l.StartListen(0, nullptr));
        port = l.port();
    }

    std::vector<uint8_t> dest;
    EXPECT_FALSE(TCPLineCmdRequest(dest, "127.0.0.1", port, "cmd"));
    EXPECT_EQ(TCPLineCmdRequest("127.0.0.1", port, "cmd"), "");
}

// ------------------------------------------------------------------ TCPLineCmdListener

TEST(TCPLineCmdListenerTest, RejectsNegativePort) {
    ScopedListener<TCPLineCmdListener> l;
    EXPECT_FALSE(l.StartListen(-1, nullptr));
}

TEST(TCPLineCmdListenerTest, ReceivesLineCommand) {
    ScopedListener<TCPLineCmdListener> l;
    std::string                        received;

    ASSERT_TRUE(l.StartListen(0, [&](SOCKET s, std::string& cmd, sockaddr_in*) {
        received = cmd;
        sendAll(s, "ok:" + cmd);
    }));
    ASSERT_TRUE(waitFor([&] { return l.IsRunning(); }));

    EXPECT_EQ(TCPLineCmdRequest("127.0.0.1", l.port(), "do something"), "ok:do something");
    EXPECT_EQ(received, "do something");
}

TEST(TCPLineCmdListenerTest, IgnoresControlCharacters) {
    ScopedListener<TCPLineCmdListener> l;
    std::string                        received;

    ASSERT_TRUE(l.StartListen(0, [&](SOCKET s, std::string& cmd, sockaddr_in*) {
        received = cmd;
        sendAll(s, "done");
    }));
    ASSERT_TRUE(waitFor([&] { return l.IsRunning(); }));

    EXPECT_EQ(rawRequest(l.port(), "a\tb\x01" "c\r\n"), "done");
    EXPECT_EQ(received, "abc");
}

}  // namespace ara
