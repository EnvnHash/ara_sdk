#include "NetworkTestCommon.h"

#include <Network/UDPReceiver.h>
#include <Network/UDPSender.h>

namespace ara {

using namespace nettest;

namespace {

bool sendUdp(int port, const std::string& msg) {
    const SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s == INVALID_SOCKET) {
        return false;
    }
    sockaddr_in sa{};
    sa.sin_family      = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sa.sin_port        = htons(static_cast<uint16_t>(port));
    const auto ret = sendto(s, msg.data(), static_cast<int>(msg.size()), 0, reinterpret_cast<sockaddr*>(&sa), sizeof(sa));
    closesocket(s);
    return ret == static_cast<decltype(ret)>(msg.size());
}

}  // namespace

TEST(UDPReceiverTest, RejectsNegativePort) {
    ScopedListener<UDPReceiver> r;
    EXPECT_FALSE(r.StartListen(-1, nullptr));
}

TEST(UDPReceiverTest, ReceivesDatagrams) {
    ScopedListener<UDPReceiver> r;
    std::mutex                  mtx;
    std::vector<std::string>    received;

    ASSERT_TRUE(r.StartListen(0, [&](char* data, int len, sockaddr_in*) {
        std::unique_lock l(mtx);
        received.emplace_back(data, static_cast<size_t>(len));
    }));
    ASSERT_TRUE(waitFor([&] { return r.IsRunning(); }));

    ASSERT_TRUE(sendUdp(r.port(), "one"));
    ASSERT_TRUE(sendUdp(r.port(), "two"));

    ASSERT_TRUE(waitFor([&] {
        std::unique_lock l(mtx);
        return received.size() == 2;
    }));
    EXPECT_EQ(received[0], "one");
    EXPECT_EQ(received[1], "two");

    EXPECT_TRUE(r.Stop());
    EXPECT_TRUE(waitFor([&] { return r.GetCycleState() == Cycler::CycleState::finished; }));
}

TEST(UDPSenderTest, RejectsInvalidArguments) {
    ScopedListener<UDPSender> s;
    EXPECT_FALSE(s.StartBroadcast(-1, 100, nullptr));
    EXPECT_FALSE(s.StartBroadcast(1234, 0, nullptr));
}

// when the emit callback has nothing to send, the sender must still wait period_ms instead of spinning
TEST(UDPSenderTest, NoBusyLoopWithoutData) {
    ScopedListener<UDPSender> s;
    std::atomic<int>          calls{0};

    ASSERT_TRUE(s.StartBroadcast(0, 50, [&](void*, int) {
        ++calls;
        return 0;
    }));
    std::this_thread::sleep_for(300ms);

    EXPECT_GE(calls, 2);
    EXPECT_LE(calls, 12);

    EXPECT_TRUE(s.Stop());
}

}  // namespace ara
