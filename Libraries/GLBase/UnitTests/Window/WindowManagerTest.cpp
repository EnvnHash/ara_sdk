#include "GLBaseUnitTestCommon.h"

namespace ara::GLBaseUnitTest::WindowManagerTest {

using namespace std::chrono_literals;

/// polls glfw events until pred() is true or the timeout elapsed
template <typename P>
static bool waitFor(P pred, std::chrono::milliseconds timeout = 3000ms) {
    const auto end = std::chrono::steady_clock::now() + timeout;
    while (!pred()) {
        if (std::chrono::steady_clock::now() > end) {
            return false;
        }
        glfwPollEvents();
        std::this_thread::sleep_for(5ms);
    }
    return true;
}

class WindowManagerTest : public GLBaseTest {
protected:
    void SetUp() override { m_wm = std::make_unique<WindowManager>(nullptr); }  // initializes glfw

    void TearDown() override {
        m_wm->destroyAll();
        m_wm.reset();
        glfwTerminate();
    }

    /// adds nr windows side by side
    std::vector<GLWindow*> addWindows(int nr, glWinPar gp = {}) {
        std::vector<GLWindow*> wins;
        for (int i = 0; i < nr; i++) {
            gp.shift = {100 + 220 * i, 100};
            gp.size  = {200, 150};
            wins.emplace_back(m_wm->addWin(gp));
            EXPECT_NE(wins.back(), nullptr);
            EXPECT_TRUE(initGLEW());  // the new window's context is current
        }
        return wins;
    }

    std::unique_ptr<WindowManager> m_wm;
};

TEST_F(WindowManagerTest, AddAndRemoveWindows) {
    EXPECT_EQ(m_wm->getFirstWin(), nullptr);
    const auto wins = addWindows(3);

    EXPECT_EQ(m_wm->getNrWindows(), 3u);
    EXPECT_EQ(m_wm->getFirstWin(), wins[0]);
    EXPECT_EQ(m_wm->getBack(), wins[2]);
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(m_wm->getWindows()->at(i).get(), wins[i]);
        EXPECT_EQ(WindowManager::getThis(wins[i]->getCtx()), m_wm.get());  // user pointer is the manager
    }

    m_wm->removeWin(wins[1], false);
    EXPECT_EQ(m_wm->getNrWindows(), 2u);
    EXPECT_EQ(m_wm->getFirstWin(), wins[0]);
    EXPECT_EQ(m_wm->getBack(), wins[2]);

    m_wm->removeWin(nullptr, false);  // no-op
    EXPECT_EQ(m_wm->getNrWindows(), 2u);

    m_wm->destroyAll();
    EXPECT_EQ(m_wm->getNrWindows(), 0u);
}

TEST_F(WindowManagerTest, RemovingFirstWindowStillAllowsAddingWindows) {
    const auto wins = addWindows(1);
    m_wm->removeWin(wins[0], false);  // was the shared context
    const auto w = m_wm->addWin(glWinPar{.size = {50, 50}});
    ASSERT_NE(w, nullptr);
    EXPECT_EQ(m_wm->getNrWindows(), 1u);
}

TEST_F(WindowManagerTest, WindowsShareTheFirstContext) {
    const auto wins = addWindows(2);
    wins[0]->makeCurrent();
    ASSERT_TRUE(initGLEW());
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glFinish();

    wins[1]->makeCurrent();
    EXPECT_TRUE(glIsTexture(tex));
    glDeleteTextures(1, &tex);
}

TEST_F(WindowManagerTest, OpenHideByIndex) {
    const auto wins = addWindows(2);
    for (const auto w : wins) {
        EXPECT_TRUE(w->isOpen());
    }

    m_wm->hide(1);
    EXPECT_TRUE(wins[0]->isOpen());
    EXPECT_FALSE(wins[1]->isOpen());
    EXPECT_FALSE(glfwGetWindowAttrib(wins[1]->getCtx(), GLFW_VISIBLE));

    m_wm->open(1);
    EXPECT_TRUE(wins[1]->isOpen());

    m_wm->hide(5);  // out of range, no-op
    m_wm->open(5);
}

TEST_F(WindowManagerTest, CloseAllStopsAndClosesWindows) {
    const auto wins = addWindows(2);
    m_wm->closeAll();
    EXPECT_FALSE(m_wm->isRunning());
    for (const auto w : wins) {
        EXPECT_FALSE(w->isOpen());
        EXPECT_TRUE(glfwWindowShouldClose(w->getCtx()));
    }
}

TEST_F(WindowManagerTest, GlobalCallbacksAreRoutedToTheirWindow) {
    const auto wins = addWindows(2);
    std::array<std::vector<std::string>, 2> log;
    for (int i = 0; i < 2; i++) {
        auto& l = log[i];
        wins[i]->addKeyCb([&l](int k, int s, int a, int m) { l.emplace_back(std::format("key {} {} {} {}", k, s, a, m)); });
        wins[i]->setCharCb([&l](int c) { l.emplace_back(std::format("char {}", c)); });
        wins[i]->setMouseButtonCb([&l](int b, int a, int m) { l.emplace_back(std::format("button {} {} {}", b, a, m)); });
        wins[i]->setMouseCursorCb([&l](double x, double y) { l.emplace_back(std::format("cursor {} {}", x, y)); });
        wins[i]->setScrollCb([&l](double x, double y) { l.emplace_back(std::format("scroll {} {}", x, y)); });
        wins[i]->setWindowPosCb([&l](int x, int y) { l.emplace_back(std::format("pos {} {}", x, y)); });
        wins[i]->setWindowMaximizeCb([&l](int f) { l.emplace_back(std::format("max {}", f)); });
        wins[i]->setWindowIconfifyCb([&l](int f) { l.emplace_back(std::format("iconify {}", f)); });
        wins[i]->setWindowFocusCb([&l](int f) { l.emplace_back(std::format("focus {}", f)); });
        wins[i]->setCloseCb([&l] { l.emplace_back("close"); });
        wins[i]->setWindowRefreshCb([&l] { l.emplace_back("refresh"); });
        wins[i]->setWindowSizeCb([&l](int w, int h) { l.emplace_back(std::format("size {} {}", w, h)); });
    }

    const auto ctx = wins[1]->getCtx();
    WindowManager::globalKeyCb(ctx, GLFW_KEY_A, 38, GLFW_PRESS, 0);
    WindowManager::globalCharCb(ctx, 97);
    WindowManager::globalMouseButCb(ctx, GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS, GLFW_MOD_CONTROL);
    WindowManager::globalMouseCursorCb(ctx, 5.5, 6.0);
    WindowManager::globalScrollCb(ctx, 0.0, 2.0);
    WindowManager::globalWindowPosCb(ctx, 30, 40);
    WindowManager::globalWindowMaximizeCb(ctx, 1);
    WindowManager::globalWindowIconifyCb(ctx, 0);
    WindowManager::globalWindowFocusCb(ctx, 1);
    WindowManager::globalWindowCloseCb(ctx);
    WindowManager::globalWindowRefreshCb(ctx);
    WindowManager::globalWindowSizeCb(ctx, 123, 45);

    EXPECT_TRUE(log[0].empty());
    EXPECT_EQ(log[1], (std::vector<std::string>{"key 65 38 1 0", "char 97", "button 1 1 2", "cursor 5.5 6", "scroll 0 2",
                                                "pos 30 40", "max 1", "iconify 0", "focus 1", "close", "refresh",
                                                "size 123 45"}));
    EXPECT_EQ(m_wm->getFocusedWin(), wins[1]);
    EXPECT_EQ(wins[1]->getWidth(), 123u);  // stored by onWindowSize
    EXPECT_EQ(wins[1]->getHeight(), 45u);
}

TEST_F(WindowManagerTest, ArrowKeysAreRemapped) {
    const auto win = addWindows(1)[0];
    std::vector<int> keys;
    win->addKeyCb([&](int k, int, int, int) { keys.emplace_back(k); });
    for (const int k : {GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_UP, GLFW_KEY_DOWN, GLFW_KEY_ESCAPE}) {
        WindowManager::globalKeyCb(win->getCtx(), k, 0, GLFW_PRESS, 0);
    }
    EXPECT_EQ(keys, (std::vector<int>{18, 20, 19, 21, GLFW_KEY_ESCAPE}));
}

TEST_F(WindowManagerTest, NoGlfwCallbacksWithoutHidInput) {
    const auto win = addWindows(1, glWinPar{.hidInput = false})[0];
    EXPECT_EQ(glfwSetKeyCallback(win->getCtx(), nullptr), nullptr);
    EXPECT_EQ(glfwSetMouseButtonCallback(win->getCtx(), nullptr), nullptr);
}

TEST_F(WindowManagerTest, GlfwCallbacksPointToGlobalCallbacks) {
    const auto win = addWindows(1)[0];
    const auto ctx = win->getCtx();
    EXPECT_EQ(glfwSetKeyCallback(ctx, WindowManager::globalKeyCb), WindowManager::globalKeyCb);
    EXPECT_EQ(glfwSetWindowSizeCallback(ctx, WindowManager::globalWindowSizeCb), WindowManager::globalWindowSizeCb);
    EXPECT_EQ(glfwSetWindowFocusCallback(ctx, WindowManager::globalWindowFocusCb), WindowManager::globalWindowFocusCb);
}

TEST_F(WindowManagerTest, RealResizeReachesWindowSizeCallback) {
    const auto win = addWindows(1)[0];
    glm::ivec2 size{};
    win->setWindowSizeCb([&](int w, int h) { size = {w, h}; });
    win->setSize(260, 180);
    EXPECT_TRUE(waitFor([&] { return size == glm::ivec2{260, 180}; })) << glm::to_string(size);
}

// BUG: callGlobalHidCb() is called without the GLContext argument, so the (GLContext, ...) callbacks never match
TEST_F(WindowManagerTest, DISABLED_GlobalHidCallbackIsCalled) {
    const auto win = addWindows(1)[0];
    GLContext calledCtx = nullptr;
    int       button = -1;
    int       owner  = 0;
    m_wm->addGlobalHidCb(winCb::MouseButton, &owner, std::function([&](GLContext c, int b, int, int) {
        calledCtx = c;
        button    = b;
    }));
    WindowManager::globalMouseButCb(win->getCtx(), GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS, 0);
    EXPECT_EQ(calledCtx, win->getCtx());
    EXPECT_EQ(button, GLFW_MOUSE_BUTTON_RIGHT);
}

TEST_F(WindowManagerTest, IterateDrawsOpenWindows) {
    const auto wins = addWindows(3);
    m_wm->hide(1);

    std::vector<std::pair<int, unsigned>> draws;  // window, ctxNr
    for (int i = 0; i < 3; i++) {
        wins[i]->setDrawFunc([&draws, i, w = wins[i]](double, double, int ctxNr) {
            EXPECT_EQ(glfwGetCurrentContext(), w->getCtx());
            draws.emplace_back(i, ctxNr);
            return true;
        });
    }

    m_wm->iterate(true);
    EXPECT_EQ(draws, (std::vector<std::pair<int, unsigned>>{{0, 0}, {2, 2}}));
    EXPECT_EQ(glfwGetCurrentContext(), nullptr);

    draws.clear();
    m_wm->iterate(false);
    EXPECT_EQ(draws, (std::vector<std::pair<int, unsigned>>{{0, 0}, {1, 1}, {2, 2}}));
}

TEST_F(WindowManagerTest, IterateAllUsesGlobalDrawFunction) {
    const auto wins = addWindows(2);
    bool winDrawCalled = false;
    wins[0]->setDrawFunc([&](double, double, int) { return winDrawCalled = true; });

    std::vector<unsigned> ctxNrs;
    m_wm->IterateAll(true, [&](double, double, unsigned ctxNr) { ctxNrs.emplace_back(ctxNr); });
    EXPECT_EQ(ctxNrs, (std::vector<unsigned>{0, 1}));
    EXPECT_FALSE(winDrawCalled);
}

TEST_F(WindowManagerTest, EventQueueKeepsUnfinishedCallbacks) {
    std::vector<std::string> ran;
    int repeat = 0;
    m_wm->addEvtLoopCb([&] { ran.emplace_back("a"); return true; });
    m_wm->addEvtLoopCb([&] { ran.emplace_back("b"); return ++repeat >= 2; });
    m_wm->addEvtLoopCb([&] { ran.emplace_back("c"); return true; });

    for (int i = 0; i < 3; i++) {
        m_wm->procEventQueue();
    }
    EXPECT_EQ(ran, (std::vector<std::string>{"a", "b", "c", "b"}));
}

TEST_F(WindowManagerTest, BreakEvtLoopStopsProcessingTheQueue) {
    std::vector<int> ran;
    for (int i = 0; i < 3; i++) {
        m_wm->addEvtLoopCb([&, i] {
            ran.emplace_back(i);
            m_wm->setBreakEvtLoop(i == 0);
            return true;
        });
    }
    m_wm->procEventQueue();  // breaks after the first, which is kept
    EXPECT_EQ(ran, (std::vector<int>{0}));

    m_wm->setBreakEvtLoop(false);
    ran.clear();
    m_wm->procEventQueue();  // first breaks again
    EXPECT_EQ(ran, (std::vector<int>{0}));
}

TEST_F(WindowManagerTest, EventLoopRunsQueuedCallbacksOnMainThread) {
    const auto mainId = std::this_thread::get_id();
    std::vector<int> order;
    std::atomic<bool> ranOnMain = true;

    std::thread t([&] {
        m_wm->getStartEventLoopSema()->wait(0);
        for (int i = 0; i < 5; i++) {
            m_wm->addEvtLoopCb([&, i] {
                ranOnMain = ranOnMain && std::this_thread::get_id() == mainId;
                order.emplace_back(i);
                if (i == 4) {
                    m_wm->stopEventLoop();
                }
                return true;
            });
        }
        GLWindow::postEmptyEvent();
    });

    m_wm->startEventLoop();  // blocks until stopEventLoop()
    t.join();

    EXPECT_EQ(order, (std::vector<int>{0, 1, 2, 3, 4}));
    EXPECT_TRUE(ranOnMain);
    EXPECT_FALSE(m_wm->isRunning());
    EXPECT_EQ(m_wm->getMainThreadId(), mainId);
}

TEST_F(WindowManagerTest, ThreadedRendering) {
    const auto wins = addWindows(2);
    std::array<std::atomic<int>, 2> nrDraws{};
    for (int i = 0; i < 2; i++) {
        wins[i]->setDrawFunc([&nrDraws, i](double, double, int) {
            ++nrDraws[i];
            return true;
        });
    }

    m_wm->startThreadedRendering();
    EXPECT_TRUE(waitFor([&] { return nrDraws[0] > 0 && nrDraws[1] > 0; }));
    for (const auto w : wins) {
        EXPECT_TRUE(w->isRunning());
    }

    m_wm->stopThreadedRendering();
    for (const auto w : wins) {
        EXPECT_FALSE(w->isRunning());
    }
}

TEST_F(WindowManagerTest, DisplayInfo) {
    int nrMon = 0;
    const auto monitors = glfwGetMonitors(&nrMon);
    ASSERT_GE(nrMon, 1);
    EXPECT_EQ(m_wm->getNrDisplays(), nrMon);
    EXPECT_EQ(m_wm->getDisplays().size(), static_cast<size_t>(nrMon));
    EXPECT_EQ(m_wm->getVideoModes().size(), static_cast<size_t>(nrMon));  // repeated calls don't add entries
    EXPECT_EQ(m_wm->getMonitorOffsets().size(), static_cast<size_t>(nrMon));

    for (int i = 0; i < nrMon; i++) {
        const auto mode = glfwGetVideoMode(monitors[i]);
        int x = 0, y = 0;
        glfwGetMonitorPos(monitors[i], &x, &y);
        EXPECT_EQ(m_wm->getDispMode(i).width, mode->width);
        EXPECT_EQ(m_wm->getDispMode(i).height, mode->height);
        EXPECT_EQ(m_wm->getDispOffsetX(i), x);
        EXPECT_EQ(m_wm->getDispOffsetY(i), y);
        EXPECT_EQ(m_wm->getDisplays()[i].width, static_cast<uint32_t>(mode->width));
    }

    // out of range
    EXPECT_EQ(m_wm->getDispMode(nrMon).width, 0);
    EXPECT_EQ(m_wm->getDispOffsetX(nrMon), 0);
    EXPECT_EQ(m_wm->getDispOffsetY(nrMon), 0);
}

// BUG: getMonitorWidth/Height check "size >= winNr - 1": index 0 underflows and returns 0, index == size reads out of bounds
TEST_F(WindowManagerTest, DISABLED_MonitorSizeOfWindow) {
    addWindows(1);
    const auto mode = glfwGetVideoMode(glfwGetPrimaryMonitor());
    EXPECT_EQ(m_wm->getMonitorWidth(0), static_cast<unsigned>(mode->width));
    EXPECT_EQ(m_wm->getMonitorHeight(0), static_cast<unsigned>(mode->height));
}

TEST_F(WindowManagerTest, Setters) {
    const auto win = addWindows(1)[0];
    m_wm->setFixFocus(win);
    EXPECT_EQ(m_wm->getFixFocus(), win);
    m_wm->setMainThreadId(std::this_thread::get_id());
    EXPECT_EQ(m_wm->getMainThreadId(), std::this_thread::get_id());
    EXPECT_EQ(m_wm->getAssetManager(), nullptr);
}

}  // namespace ara::GLBaseUnitTest::WindowManagerTest
