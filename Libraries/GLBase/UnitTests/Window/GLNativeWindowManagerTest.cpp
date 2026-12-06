#include "GLBaseUnitTestCommon.h"
#include <WindowManagement/GLNativeWindowManager.h>

namespace ara::GLBaseUnitTest::GLNativeWindowManagerTest {

class GLNativeWindowManagerTest : public GLBaseTest {
protected:
    void SetUp() override { ASSERT_TRUE(glfwInit()); }  // addWin() doesn't initialize glfw

    void TearDown() override {
        for (const auto& w : m_wm.m_windows) {
            w->destroy(false);
        }
        m_wm.m_windows.clear();
        glfwTerminate();
    }

    /// shareCont is set explicitly, see DISABLED_SecondWindowSharesFirstContext
    GLWindow* add(void* shareCont = nullptr, int idx = 0) {
        glWinPar gp{.shift = {100 + 220 * idx, 100}, .size = {200, 150}, .shareCont = shareCont};
        const auto w = static_cast<GLWindow*>(m_wm.addWin(gp));
        EXPECT_NE(w, nullptr);
        EXPECT_TRUE(initGLEW());
        return w;
    }

    std::vector<GLWindow*> addTwo() {
        const auto w0 = add();
        return {w0, add(w0->getCtx(), 1)};
    }

    GLNativeWindowManager m_wm;
};

TEST_F(GLNativeWindowManagerTest, AddWinOverridesParameters) {
    glWinPar gp{.doInit = true, .nrSamples = 8, .size = {100, 100}};
    const auto w = m_wm.addWin(gp);
    ASSERT_NE(w, nullptr);
    EXPECT_FALSE(gp.doInit);
    EXPECT_EQ(gp.nrSamples, 2u);
    EXPECT_EQ(m_wm.getNrWindows(), 1u);
    EXPECT_EQ(m_wm.getFirstWin(), w);
    EXPECT_EQ(m_wm.getBack(), w);
    EXPECT_TRUE(w->isOpen());
}

// BUG: addWin() stores the GLWindow object (not its GLFWwindow handle) as m_shareCtx and passes it to glfwCreateWindow
TEST_F(GLNativeWindowManagerTest, DISABLED_SecondWindowSharesFirstContext) {
    add();
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glFinish();

    glWinPar gp{.size = {100, 100}};
    ASSERT_NE(m_wm.addWin(gp), nullptr);
    EXPECT_TRUE(glIsTexture(tex));
}

TEST_F(GLNativeWindowManagerTest, GetInd) {
    const auto wins = addTwo();
    EXPECT_EQ(m_wm.getInd(wins[0]), 0u);
    EXPECT_EQ(m_wm.getInd(wins[1]), 1u);
    EXPECT_EQ(m_wm.getInd(nullptr), 0u);  // unknown windows map to 0
}

TEST_F(GLNativeWindowManagerTest, KeyCallbacks) {
    const auto wins = addTwo();
    std::vector<std::string> log;
    m_wm.addKeyCallback(1, [&](int k, int s, int a, int m) { log.emplace_back(std::format("win1 {} {} {} {}", k, s, a, m)); });
    m_wm.addKeyCallback(1, [&](int k, int, int, int) { log.emplace_back(std::format("win1b {}", k)); });
    m_wm.addKeyCallback(5, [&](int, int, int, int) { log.emplace_back("invalid"); });  // logs an error
    m_wm.setGlobalKeyCallback([&](GLWindow* w, int k, int, int, int) {
        log.emplace_back(std::format("global {} {}", m_wm.getInd(w), k));
    });

    m_wm.gWinKeyCallback(wins[1], 65, 1, 2, 3);
    m_wm.gWinKeyCallback(wins[0], 66, 0, 0, 0);
    EXPECT_EQ(log, (std::vector<std::string>{"win1 65 1 2 3", "win1b 65", "global 1 65", "global 0 66"}));
}

TEST_F(GLNativeWindowManagerTest, MouseCallbacksGetLastCursorPosition) {
    const auto win = add();
    std::vector<std::string> log;
    m_wm.addCursorCallback(0, [&](double x, double y) { log.emplace_back(std::format("cursor {} {}", x, y)); });
    m_wm.addMouseButCallback(0, [&](int b, int a, int m, double x, double y) {
        log.emplace_back(std::format("button {} {} {} {} {}", b, a, m, x, y));
    });
    m_wm.setGlobalMouseCursorCallback([&](GLWindow*, double x, double) { log.emplace_back(std::format("gcursor {}", x)); });
    m_wm.setGlobalMouseButtonCallback([&](GLWindow*, int b, int, int) { log.emplace_back(std::format("gbutton {}", b)); });
    m_wm.addCursorCallback(3, [&](double, double) { log.emplace_back("invalid"); });
    m_wm.addMouseButCallback(3, [&](int, int, int, double, double) { log.emplace_back("invalid"); });

    m_wm.gMouseCursorCallback(win, 10.0, 20.0);
    m_wm.gMouseButCallback(win, 1, 1, 0);
    EXPECT_EQ(log, (std::vector<std::string>{"cursor 10 20", "gcursor 10", "button 1 1 0 10 20", "gbutton 1"}));
    EXPECT_EQ(m_wm.m_lastMousePos, glm::vec2(10.f, 20.f));
}

TEST_F(GLNativeWindowManagerTest, OpenHideByIndex) {
    const auto wins = addTwo();
    m_wm.hide(1);
    EXPECT_TRUE(wins[0]->isOpen());
    EXPECT_FALSE(wins[1]->isOpen());
    m_wm.open(1);
    EXPECT_TRUE(wins[1]->isOpen());
    m_wm.open(7);  // out of range, no-op
    m_wm.hide(7);
}

TEST_F(GLNativeWindowManagerTest, CloseAll) {
    const auto wins = addTwo();
    m_wm.closeAll();
    EXPECT_FALSE(m_wm.isRunning());
    for (const auto w : wins) {
        EXPECT_FALSE(w->isOpen());
    }
}

TEST_F(GLNativeWindowManagerTest, IterateDrawsOpenWindows) {
    const auto wins = addTwo();
    std::vector<unsigned> ctxNrs;
    m_wm.setDispFunc([&](double, double, unsigned ctxNr) {
        EXPECT_EQ(glfwGetCurrentContext(), wins[ctxNr]->getCtx());
        ctxNrs.emplace_back(ctxNr);
    });

    m_wm.iterate(true);
    EXPECT_EQ(ctxNrs, (std::vector<unsigned>{0, 1}));

    m_wm.hide(0);
    ctxNrs.clear();
    m_wm.iterate(true);
    EXPECT_EQ(ctxNrs, (std::vector<unsigned>{1}));

    ctxNrs.clear();
    m_wm.iterate(false);
    EXPECT_EQ(ctxNrs, (std::vector<unsigned>{0, 1}));
}

TEST_F(GLNativeWindowManagerTest, IterateProcessesOpenRequests) {
    const auto win = add();
    m_wm.hide(0);
    ASSERT_FALSE(win->isOpen());
    win->requestOpen(true);

    int nrDraws = 0;
    m_wm.IterateAll(true, [&](double, double, unsigned) { ++nrDraws; });
    EXPECT_TRUE(win->isOpen());
    EXPECT_EQ(nrDraws, 1);

    // IterateAll without a function doesn't iterate
    m_wm.IterateAll(true, nullptr);
    EXPECT_EQ(nrDraws, 1);
}

TEST_F(GLNativeWindowManagerTest, RunMainLoopUntilStopped) {
    add();
    int nrFrames = 0;
    m_wm.runMainLoop([&](double, double, unsigned) {
        if (++nrFrames == 3) {
            m_wm.stop();
        }
    });
    EXPECT_EQ(nrFrames, 3);
    EXPECT_FALSE(m_wm.isRunning());
    m_wm.m_windows.clear();  // runMainLoop destroyed the windows (and terminated glfw)
}

TEST_F(GLNativeWindowManagerTest, DisplayOffsetsOutOfRange) {
    EXPECT_EQ(m_wm.getDispOffsetX(100), 0);
    EXPECT_EQ(m_wm.getDispOffsetY(100), 0);
}

}  // namespace ara::GLBaseUnitTest::GLNativeWindowManagerTest
