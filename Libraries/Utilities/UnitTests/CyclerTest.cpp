#include <UtilityUnitTestCommon.h>
#include <ThreadedTasks/Cycler.h>

using namespace std::chrono_literals;

namespace ara {

namespace {

bool waitFor(const std::function<bool()>& pred, std::chrono::milliseconds timeout = 2000ms) {
    const auto end = std::chrono::steady_clock::now() + timeout;
    while (!pred()) {
        if (std::chrono::steady_clock::now() > end) {
            return false;
        }
        std::this_thread::sleep_for(1ms);
    }
    return true;
}

// Runs until stop is requested; OnCycle's return value is configurable.
class TestCycler : public Cycler {
public:
    // The cycle thread is detached and still calls m_stopCondition.notify() right after setting the final state.
    // Give it a moment to leave before the object is destroyed.
    ~TestCycler() override { std::this_thread::sleep_for(20ms); }

    std::atomic<bool> stopRequested{false};
    std::atomic<int>  cycles{0};
    bool              result        = true;
    bool              allowStop     = true;
    bool              runUntilStopped = true;

protected:
    bool OnCycle() override {
        ++cycles;
        while (runUntilStopped && !stopRequested) {
            std::this_thread::sleep_for(1ms);
        }
        return result;
    }

    bool OnCycleStop() override {
        if (!allowStop) {
            return false;
        }
        stopRequested = true;
        return true;
    }
};

}  // namespace

TEST(CyclerTest, InitialState) {
    TestCycler c;
    EXPECT_EQ(c.GetCycleState(), Cycler::CycleState::none);
    EXPECT_FALSE(c.IsRunning());
}

TEST(CyclerTest, StartRunsAndStopFinishes) {
    TestCycler c;
    ASSERT_TRUE(c.Start());
    ASSERT_TRUE(waitFor([&] { return c.IsRunning(); }));

    // a second start while running is rejected
    EXPECT_FALSE(c.Start());

    EXPECT_TRUE(c.Stop());
    EXPECT_EQ(c.GetCycleState(), Cycler::CycleState::finished);
    EXPECT_EQ(c.cycles, 1);
}

TEST(CyclerTest, StopWhenNotRunningFails) {
    TestCycler c;
    EXPECT_FALSE(c.Stop());
}

TEST(CyclerTest, FailingCycleSetsErrorState) {
    TestCycler c;
    c.runUntilStopped = false;
    c.result          = false;
    ASSERT_TRUE(c.Start());
    ASSERT_TRUE(waitFor([&] { return c.GetCycleState() == Cycler::CycleState::err_failed; }));
}

TEST(CyclerTest, RestartAfterFinishedAndAfterError) {
    TestCycler c;
    c.runUntilStopped = false;
    ASSERT_TRUE(c.Start());
    ASSERT_TRUE(waitFor([&] { return c.GetCycleState() == Cycler::CycleState::finished; }));

    c.result = false;
    ASSERT_TRUE(c.Start());
    ASSERT_TRUE(waitFor([&] { return c.GetCycleState() == Cycler::CycleState::err_failed; }));

    c.result = true;
    ASSERT_TRUE(c.Start());
    ASSERT_TRUE(waitFor([&] { return c.GetCycleState() == Cycler::CycleState::finished; }));
    EXPECT_EQ(c.cycles, 3);
}

TEST(CyclerTest, OnCycleStopVetoKeepsRunning) {
    TestCycler c;
    c.allowStop = false;
    ASSERT_TRUE(c.Start());
    ASSERT_TRUE(waitFor([&] { return c.IsRunning(); }));

    EXPECT_TRUE(c.Stop());  // Stop() reports that it was called on a running cycler...
    EXPECT_TRUE(c.IsRunning());  // ...but the veto keeps it running

    // clean up
    c.allowStop = true;
    EXPECT_TRUE(c.Stop());
    EXPECT_EQ(c.GetCycleState(), Cycler::CycleState::finished);
}

TEST(CyclerTest, AsyncStop) {
    TestCycler c;
    ASSERT_TRUE(c.Start());
    ASSERT_TRUE(waitFor([&] { return c.IsRunning(); }));

    EXPECT_TRUE(c.Stop(true));
    EXPECT_TRUE(waitFor([&] { return c.GetCycleState() == Cycler::CycleState::finished; }));
}

}  // namespace ara
