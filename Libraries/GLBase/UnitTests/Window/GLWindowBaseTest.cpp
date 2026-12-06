#include "GLBaseUnitTestCommon.h"
#include <WindowManagement/GLWindowBase.h>

// GLWindowBase's callback dispatching and state flags, tested through a window-less stub

namespace ara::GLBaseUnitTest::GLWindowBaseTest {

class StubWindow : public GLWindowBase {
public:
    bool  create(const glWinPar&) override { return true; }
    void  open() override {}
    void  close() override {}
    void  swap() override {}
    void  setVSync(bool) override {}
    void  destroy() override {}
    void  minimize() override {}
    void  restore() override {}
    void  resize(GLsizei, GLsizei) override {}
    void* getNativeCtx() override { return nullptr; }
    void  onWindowSize(int, int) override {}

    void setHidBlocked(bool v) { m_hidBlocked = v; }
};

using GLWindowBaseTest = GLBaseTest;

TEST_F(GLWindowBaseTest, AllKeyCallbacksAreCalledInOrder) {
    StubWindow w;
    std::vector<std::array<int, 5>> calls;
    for (int i = 0; i < 3; i++) {
        w.addKeyCb([&calls, i](int k, int s, int a, int m) { calls.push_back({i, k, s, a, m}); });
    }
    w.onKey(1, 2, 3, 4);
    EXPECT_EQ(calls, (std::vector<std::array<int, 5>>{{0, 1, 2, 3, 4}, {1, 1, 2, 3, 4}, {2, 1, 2, 3, 4}}));
}

TEST_F(GLWindowBaseTest, CallbacksReceiveTheirArguments) {
    StubWindow w;
    std::vector<std::string> log;
    auto rec = [&log](const std::string& s) { log.emplace_back(s); };

    w.setCharCb([&](int c) { rec("char " + std::to_string(c)); });
    w.setMouseButtonCb([&](int b, int a, int m) { rec(std::format("button {} {} {}", b, a, m)); });
    w.setMouseCursorCb([&](double x, double y) { rec(std::format("cursor {} {}", x, y)); });
    w.setScrollCb([&](double x, double y) { rec(std::format("scroll {} {}", x, y)); });
    w.setWindowPosCb([&](int x, int y) { rec(std::format("pos {} {}", x, y)); });
    w.setWindowMaximizeCb([&](int f) { rec(std::format("max {}", f)); });
    w.setWindowIconfifyCb([&](int f) { rec(std::format("iconify {}", f)); });
    w.setWindowFocusCb([&](int f) { rec(std::format("focus {}", f)); });
    w.setCloseCb([&] { rec("close"); });
    w.setWindowRefreshCb([&] { rec("refresh"); });

    w.onChar(65);
    w.onMouseButton(1, 2, 3);
    w.onMouseCursor(1.5, 2.5);
    w.onScroll(0.5, -1);
    w.onWindowPos(10, 20);
    w.onWindowMaximize(1);
    w.onWindowIconify(1);
    w.onWindowFocus(0);
    w.onWindowClose();
    w.onWindowRefresh();

    EXPECT_EQ(log, (std::vector<std::string>{"char 65", "button 1 2 3", "cursor 1.5 2.5", "scroll 0.5 -1", "pos 10 20",
                                             "max 1", "iconify 1", "focus 0", "close", "refresh"}));
}

TEST_F(GLWindowBaseTest, UnsetCallbacksAreIgnored) {
    StubWindow w;
    w.onKey(1, 2, 3, 4);
    w.onChar(1);
    w.onMouseButton(1, 2, 3);
    w.onMouseCursor(1, 2);
    w.onScroll(1, 2);
    w.onWindowPos(1, 2);
    w.onWindowMaximize(1);
    w.onWindowIconify(1);
    w.onWindowFocus(1);
    w.onWindowClose();
    w.onWindowRefresh();
    SUCCEED();
}

TEST_F(GLWindowBaseTest, BlockedHidSuppressesOnlyInputCallbacks) {
    StubWindow w;
    int hid = 0, win = 0;
    w.addKeyCb([&](int, int, int, int) { ++hid; });
    w.setCharCb([&](int) { ++hid; });
    w.setMouseButtonCb([&](int, int, int) { ++hid; });
    w.setMouseCursorCb([&](double, double) { ++hid; });
    w.setScrollCb([&](double, double) { ++hid; });
    w.setWindowPosCb([&](int, int) { ++win; });
    w.setWindowFocusCb([&](int) { ++win; });
    w.setCloseCb([&] { ++win; });

    auto fireAll = [&] {
        w.onKey(0, 0, 0, 0);
        w.onChar(0);
        w.onMouseButton(0, 0, 0);
        w.onMouseCursor(0, 0);
        w.onScroll(0, 0);
        w.onWindowPos(0, 0);
        w.onWindowFocus(0);
        w.onWindowClose();
    };

    w.setHidBlocked(true);
    fireAll();
    EXPECT_EQ(hid, 0);
    EXPECT_EQ(win, 3);

    w.setHidBlocked(false);
    fireAll();
    EXPECT_EQ(hid, 5);
    EXPECT_EQ(win, 6);
}

TEST_F(GLWindowBaseTest, GlCbIsExecutedOnceAndOnlyWhileRunning) {
    StubWindow w;
    int ran = 0;
    w.setGlCb([&] { ++ran; });

    w.execGlCb();  // not running
    EXPECT_EQ(ran, 0);

    w.setIsRunning(true);
    EXPECT_TRUE(w.isRunning());
    w.execGlCb();
    w.execGlCb();
    EXPECT_EQ(ran, 1);
}

TEST_F(GLWindowBaseTest, DrawFuncRoundTrip) {
    StubWindow w;
    EXPECT_FALSE(w.getDrawFunc());
    w.setDrawFunc([](double t, double, int ctx) { return t > 1.0 && ctx == 2; });
    ASSERT_TRUE(w.getDrawFunc());
    EXPECT_TRUE(w.getDrawFunc()(2.0, 0.0, 2));
    EXPECT_FALSE(w.getDrawFunc()(0.0, 0.0, 2));
}

TEST_F(GLWindowBaseTest, StateFlags) {
    StubWindow w;
    EXPECT_FALSE(w.isInited());
    EXPECT_FALSE(w.isOpen());
    EXPECT_FALSE(w.getRequestOpen());
    EXPECT_FALSE(w.getRequestClose());
    EXPECT_FALSE(w.getForceRedraw());

    w.setIsInited(true);
    w.requestOpen(true);
    w.requestClose(true);
    w.forceRedraw();
    EXPECT_TRUE(w.isInited());
    EXPECT_TRUE(w.getRequestOpen());
    EXPECT_TRUE(w.getRequestClose());
    EXPECT_TRUE(w.getForceRedraw());
}

TEST_F(GLWindowBaseTest, Virt2RealUsesContentScale) {
    StubWindow w;
    EXPECT_EQ(w.virt2RealX(100), 100);
    w.getContentScale() = {1.5f, 2.f};
    EXPECT_EQ(w.virt2RealX(100), 150);
    EXPECT_EQ(w.virt2RealY(100), 200);
}

}  // namespace ara::GLBaseUnitTest::GLWindowBaseTest
