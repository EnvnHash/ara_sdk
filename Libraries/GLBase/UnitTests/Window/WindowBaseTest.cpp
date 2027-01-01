#include "GLBaseUnitTestCommon.h"
#include <WindowManagement/WindowBase.h>

// WindowBase is pure bookkeeping (HID event queues, gl callback map), no GL context is needed

namespace ara::GLBaseUnitTest::WindowBaseTest {

/// records every synced on...() call as a readable string
class RecordingWindow : public WindowBase {
public:
    bool draw(double, double, int) override { return true; }
    void onKeyDown(int k, bool s, bool c, bool a) override { log("keyDown", k, s, c, a); }
    void onKeyUp(int k, bool s, bool c, bool a) override { log("keyUp", k, s, c, a); }
    void onChar(unsigned int cp) override { log("char", cp); }
    void onMouseDownLeft(float x, float y, bool s, bool c, bool a) override { log("downLeft", x, y, s, c, a); }
    void onMouseDownLeftNoDrag(float x, float y) override { log("downLeftNoDrag", x, y); }
    void onMouseUpLeft() override { log("upLeft"); }
    void onMouseDownMiddle(float x, float y, bool s, bool c, bool a) override { log("downMiddle", x, y, s, c, a); }
    void onMouseUpMiddle() override { log("upMiddle"); }
    void onMouseDownRight(float x, float y, bool s, bool c, bool a) override { log("downRight", x, y, s, c, a); }
    void onMouseUpRight() override { log("upRight"); }
    void onMouseMove(float x, float y, ushort m) override { log("move", x, y, m); }
    void onWheel(float d) override { log("wheel", d); }
    void onScale(float f, float x, float y) override { log("scale", f, x, y); }
    void onResizeDone() override {}
    void onSetViewport(int x, int y, int w, int h) override { log("viewport", x, y, w, h); }

    template <typename... Args>
    void log(const std::string& name, Args... args) {
        std::stringstream ss;
        ss << name;
        ((ss << " " << args), ...);
        calls.emplace_back(ss.str());
    }

    /// returns the recorded calls sorted, for events whose processing order is not specified
    std::vector<std::string> sortedCalls() const {
        auto c = calls;
        std::ranges::sort(c);
        return c;
    }

    auto  viewPort() const { return s_viewPort; }
    auto  windowViewport() const { return s_windowViewport; }
    bool  userIsScaling() const { return s_userIsScaling; }
    void  setDevicePixelRatio(float r) { s_devicePixelRatio = r; }

    std::vector<std::string> calls;
};

using WindowBaseTest = GLBaseTest;

TEST_F(WindowBaseTest, InitSetsViewportsAndOrthoMatrix) {
    RecordingWindow w;
    w.setDevicePixelRatio(2.f);
    w.init({10, 20}, {300, 200});

    EXPECT_EQ(w.windowViewport(), glm::vec4(10.f, 20.f, 300.f, 200.f));
    EXPECT_EQ(w.viewPort(), glm::vec4(10.f, 20.f, 600.f, 400.f));  // in hw pixels
    EXPECT_EQ(*w.getOrthoMat(), glm::ortho(0.f, 300.f, 200.f, 0.f));
}

TEST_F(WindowBaseTest, NothingIsDispatchedBeforeProcHid) {
    RecordingWindow w;
    w.osKeyDown(1, false, false, false);
    w.osMouseUpLeft();
    EXPECT_TRUE(w.calls.empty());
    w.procHid();
    EXPECT_EQ(w.calls.size(), 2u);
}

TEST_F(WindowBaseTest, KeyEventsAreAllKeptInOrder) {
    RecordingWindow w;
    for (int k = 0; k < 3; k++) {
        w.osKeyDown(k, k == 0, k == 1, k == 2);
    }
    w.procHid();
    EXPECT_EQ(w.calls, (std::vector<std::string>{"keyDown 0 1 0 0", "keyDown 1 0 1 0", "keyDown 2 0 0 1"}));

    // queues are emptied
    w.calls.clear();
    w.procHid();
    EXPECT_TRUE(w.calls.empty());
}

TEST_F(WindowBaseTest, KeyDownIsDispatchedBeforeKeyUp) {
    RecordingWindow w;
    w.osKeyDown(1, false, false, false);
    w.osKeyUp(1, false, false, false);
    w.procHid();
    EXPECT_EQ(w.calls, (std::vector<std::string>{"keyDown 1 0 0 0", "keyUp 1 0 0 0"}));
}

TEST_F(WindowBaseTest, MouseEventsAreCoalescedToTheLatest) {
    RecordingWindow w;
    w.osMouseMove(1.f, 2.f, 0);
    w.osMouseMove(3.f, 4.f, 1);
    w.osWheel(1.f);
    w.osWheel(-2.f);
    w.osChar('a');
    w.osChar('b');
    w.procHid();
    EXPECT_EQ(w.sortedCalls(), (std::vector<std::string>{"char 98", "move 3 4 1", "wheel -2"}));
}

TEST_F(WindowBaseTest, EveryHidEventTypeIsDispatched) {
    RecordingWindow w;
    w.osMouseDownLeft(1.f, 2.f, true, false, false);
    w.osMouseDownLeftNoDrag(3.f, 4.f);
    w.osMouseUpLeft();
    w.osMouseDownMiddle(5.f, 6.f, false, true, false);
    w.osMouseUpMiddle();
    w.osMouseDownRight(7.f, 8.f, false, false, true);
    w.osMouseUpRight();
    w.osScale(2.f, 9.f, 10.f);
    w.osSetViewport(1, 2, 3, 4);
    w.procHid();

    EXPECT_EQ(w.sortedCalls(), (std::vector<std::string>{"downLeft 1 2 1 0 0", "downLeftNoDrag 3 4", "downMiddle 5 6 0 1 0",
                                                          "downRight 7 8 0 0 1", "scale 2 9 10", "upLeft", "upMiddle",
                                                          "upRight", "viewport 1 2 3 4"}));
}

TEST_F(WindowBaseTest, ClickWithinOneFrameIsDeliveredDownBeforeUp) {
    RecordingWindow w;
    w.osMouseDownLeft(1.f, 2.f, false, false, false);
    w.osMouseUpLeft();
    w.procHid();
    EXPECT_EQ(w.calls, (std::vector<std::string>{"downLeft 1 2 0 0 0", "upLeft"}));
}

/// the draw loop was busy during several clicks
TEST_F(WindowBaseTest, SeveralClicksWithinOneFrameKeepTheirOrder) {
    RecordingWindow w;
    w.osMouseUpLeft();
    w.osMouseDownLeft(1.f, 2.f, false, false, false);
    w.osMouseMove(3.f, 4.f, 0);
    w.osMouseMove(5.f, 6.f, 0);
    w.osMouseUpLeft();
    w.osMouseMove(7.f, 8.f, 0);
    w.osMouseDownLeft(7.f, 8.f, false, false, false);
    w.osMouseUpLeft();
    w.procHid();
    EXPECT_EQ(w.calls, (std::vector<std::string>{"upLeft", "downLeft 1 2 0 0 0", "move 5 6 0", "upLeft", "move 7 8 0",
                                                 "downLeft 7 8 0 0 0", "upLeft"}));
}

/// events may arrive while others are processed
TEST_F(WindowBaseTest, EventsCanBeAddedWhileProcessing) {
    struct AddingWindow : RecordingWindow {
        void onMouseUpLeft() override {
            RecordingWindow::onMouseUpLeft();
            std::thread([this] { osWheel(1.f); }).join();
        }
    } w;
    w.osMouseUpLeft();
    w.procHid();
    EXPECT_EQ(w.calls, (std::vector<std::string>{"upLeft"}));
    w.procHid();
    EXPECT_EQ(w.calls, (std::vector<std::string>{"upLeft", "wheel 1"}));
}

TEST_F(WindowBaseTest, ZeroSizedViewportIsIgnored) {
    RecordingWindow w;
    w.osSetViewport(0, 0, 0, 10);
    w.osSetViewport(0, 0, 10, 0);
    w.procHid();
    EXPECT_TRUE(w.calls.empty());
}

TEST_F(WindowBaseTest, ScaleBeginEndToggleScalingFlag) {
    RecordingWindow w;
    w.osScaleBegin();
    w.procHid();
    EXPECT_TRUE(w.userIsScaling());
    w.osScaleEnd();
    w.procHid();
    EXPECT_FALSE(w.userIsScaling());
}

TEST_F(WindowBaseTest, ProcChangeWinRunsEachEventOnce) {
    RecordingWindow w;
    std::vector<std::string> ran;
    w.osMinimize([&] { ran.emplace_back("min"); });
    w.osMaximize([&] { ran.emplace_back("max"); });
    w.osSetWinPos([&] { ran.emplace_back("pos"); });
    w.osResize([&] { ran.emplace_back("resize"); });
    w.osResize([&] { ran.emplace_back("resize2"); });  // replaces the previous resize

    w.procChangeWin();
    std::ranges::sort(ran);
    EXPECT_EQ(ran, (std::vector<std::string>{"max", "min", "pos", "resize2"}));

    ran.clear();
    w.procChangeWin();
    EXPECT_TRUE(ran.empty());
}

TEST_F(WindowBaseTest, GlCallbackRegistry) {
    RecordingWindow w;
    int a = 0, b = 0;
    w.addGlCb(&a, "f1", [] { return true; });
    w.addGlCb(&a, "f2", [] { return true; });
    w.addGlCb(&b, "f1", [] { return true; });

    EXPECT_TRUE(w.hasCb(&a, "f1"));
    EXPECT_TRUE(w.hasCb(&a, "f2"));
    EXPECT_TRUE(w.hasCb(&b, "f1"));
    EXPECT_FALSE(w.hasCb(&b, "f2"));
    EXPECT_FALSE(w.hasCb(nullptr, "f1"));

    w.eraseGlCb(&a, "f1");
    EXPECT_FALSE(w.hasCb(&a, "f1"));
    EXPECT_TRUE(w.hasCb(&a, "f2"));

    w.eraseGlCb(&a);
    EXPECT_FALSE(w.hasCb(&a, "f2"));
    EXPECT_TRUE(w.hasCb(&b, "f1"));

    w.eraseGlCb(&a, "doesNotExist");  // no-op
    w.eraseGlCb(nullptr);

    w.clearGlCbQueue();
    EXPECT_FALSE(w.hasCb(&b, "f1"));
}

TEST_F(WindowBaseTest, AddGlCbWithSameNameReplaces) {
    RecordingWindow w;
    int obj = 0, ran = 0;
    w.addGlCb(&obj, "f", [&] { ran = 1; return true; });
    w.addGlCb(&obj, "f", [&] { ran = 2; return true; });
    w.iterateGlCallbacks();
    EXPECT_EQ(ran, 2);
}

TEST_F(WindowBaseTest, IterateGlCallbacksRemovesOnlyFinishedCallbacks) {
    RecordingWindow w;
    int obj = 0, once = 0, repeat = 0;
    w.addGlCb(&obj, "once", [&] { ++once; return true; });
    w.addGlCb(&obj, "repeat", [&] { return ++repeat >= 3; });

    for (int i = 0; i < 5; i++) {
        w.iterateGlCallbacks();
    }
    EXPECT_EQ(once, 1);
    EXPECT_EQ(repeat, 3);
    EXPECT_FALSE(w.hasCb(&obj, "once"));
    EXPECT_FALSE(w.hasCb(&obj, "repeat"));
}

TEST_F(WindowBaseTest, GlCallbacksMayAddOthers) {
    RecordingWindow w;
    int added = 0, replaced = 0;
    // added ones run the next time, also if they replace the running one
    w.addGlCb(&added, "f", [&] {
        for (int i = 0; i < 100; ++i) {
            w.addGlCb(&added, "new" + std::to_string(i), [&] { ++added; return true; });
        }
        w.addGlCb(&added, "f", [&] { ++replaced; return true; });
        return true;
    });
    w.iterateGlCallbacks();
    EXPECT_EQ(added, 0);
    EXPECT_EQ(replaced, 0);
    w.iterateGlCallbacks();
    EXPECT_EQ(added, 100);
    EXPECT_EQ(replaced, 1);
    EXPECT_FALSE(w.hasCb(&added, "f"));
}

TEST_F(WindowBaseTest, GlCallbacksFromOtherThreadsAreAllProcessed) {
    RecordingWindow w;
    constexpr int nrThreads = 4, nrPerThread = 2000;
    std::array<int, nrThreads> objs{};
    int ran = 0;
    std::atomic<int> running = nrThreads;
    std::vector<std::thread> threads;
    for (int t = 0; t < nrThreads; ++t) {
        threads.emplace_back([&, t] {
            for (int i = 0; i < nrPerThread; ++i) {
                w.addGlCb(&objs[t], std::to_string(i), [&ran] { ++ran; return true; });
            }
            --running;
        });
    }
    while (running) {
        w.iterateGlCallbacks();
    }
    for (auto& t : threads) {
        t.join();
    }
    w.iterateGlCallbacks();
    EXPECT_EQ(ran, nrThreads * nrPerThread);
}

TEST_F(WindowBaseTest, GlCallbackRegistryWorksWhileDrawMutexIsLocked) {
    RecordingWindow w;
    int obj = 0;
    std::unique_lock lock(*w.getDrawMtx());
    w.addGlCb(&obj, "f", [] { return true; });
    EXPECT_TRUE(w.hasCb(&obj, "f"));
    w.eraseGlCb(&obj, "f");
    EXPECT_FALSE(w.hasCb(&obj, "f"));
    EXPECT_TRUE(lock.owns_lock());
}

TEST_F(WindowBaseTest, HidEventsFromOtherThreadsAreAllCollected) {
    RecordingWindow w;
    constexpr int nrThreads = 4, nrPerThread = 50;
    std::vector<std::thread> threads;
    for (int t = 0; t < nrThreads; t++) {
        threads.emplace_back([&w, t] {
            for (int i = 0; i < nrPerThread; i++) {
                w.osKeyDown(t * nrPerThread + i, false, false, false);
            }
        });
    }
    for (auto& t : threads) {
        t.join();
    }
    w.procHid();
    EXPECT_EQ(w.calls.size(), static_cast<size_t>(nrThreads * nrPerThread));
}

}  // namespace ara::GLBaseUnitTest::WindowBaseTest
