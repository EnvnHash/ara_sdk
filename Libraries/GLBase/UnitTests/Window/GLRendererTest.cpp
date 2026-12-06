#include "GLBaseUnitTestCommon.h"
#include <GLRenderer.h>

// GLRenderer beyond repeated init/close (see GLRendererTest.cpp in the parent folder)

namespace ara::GLBaseUnitTest::GLRendererClassTest {

using namespace std::chrono_literals;

/// exposes the process steps
class TestRenderer : public GLRenderer {
public:
    void setStep(winProcStep s, std::function<void()> f) {
        std::unique_lock l(s_drawMtx);
        m_procSteps[s].func = std::move(f);
    }
};

class GLRendererClassTest : public GLBaseTest {
protected:
    void SetUp() override {
        ASSERT_TRUE(m_glbase.init(false));
        m_glbase.startGlCallbackProcLoop();  // needed by GLRenderer::close
        m_rend.setGlBase(&m_glbase);
    }

    void TearDown() override {
        m_rend.close(true);
        m_glbase.stopProcCallbackLoop();
        m_glbase.destroy(true);
    }

    void init(bool hidden = true) { ASSERT_TRUE(m_rend.init("renderer", kPos, kSize, hidden)); }

    template <typename P>
    static bool waitFor(P pred, std::chrono::milliseconds timeout = 3000ms) {
        const auto end = std::chrono::steady_clock::now() + timeout;
        while (!pred()) {
            if (std::chrono::steady_clock::now() > end) {
                return false;
            }
            glfwPollEvents();
            std::this_thread::sleep_for(2ms);
        }
        return true;
    }

    static constexpr glm::ivec2 kPos{100, 100};
    static constexpr glm::ivec2 kSize{320, 240};

    GLBase       m_glbase;
    TestRenderer m_rend;
};

TEST_F(GLRendererClassTest, InitCreatesWindowAndResources) {
    EXPECT_FALSE(m_rend.isInited());
    ASSERT_NO_FATAL_FAILURE(init());

    EXPECT_TRUE(m_rend.isInited());
    ASSERT_NE(m_rend.getWin(), nullptr);
    EXPECT_FALSE(m_rend.isOpen());
    EXPECT_EQ(m_glbase.getWinMan()->getNrWindows(), 2u);
    EXPECT_EQ(m_glbase.getWinMan()->getBack(), m_rend.getWin());
    EXPECT_NE(m_rend.getStdQuad(), nullptr);
    EXPECT_NE(m_rend.getStdFlipQuad(), nullptr);
    EXPECT_EQ(*m_rend.getOrthoMat(), glm::ortho(0.f, static_cast<float>(kSize.x), static_cast<float>(kSize.y), 0.f));

    EXPECT_TRUE(m_glbase.isRunning());          // the GLBase loop was stopped for context sharing and restarted
    EXPECT_TRUE(m_rend.getWin()->isRunning());  // the renderer's draw thread
}

TEST_F(GLRendererClassTest, CloseRemovesWindow) {
    ASSERT_NO_FATAL_FAILURE(init());
    m_rend.close(true);
    EXPECT_FALSE(m_rend.isInited());
    EXPECT_FALSE(m_rend.isOpen());
    EXPECT_EQ(m_glbase.getWinMan()->getNrWindows(), 1u);
    m_rend.close(true);  // no-op
    EXPECT_EQ(m_glbase.getWinMan()->getNrWindows(), 1u);
}

TEST_F(GLRendererClassTest, CloseFromOtherThreadIsQueuedToMainThread) {
    ASSERT_NO_FATAL_FAILURE(init());
    std::thread t([&] { m_rend.close(); });
    t.join();
    EXPECT_TRUE(m_rend.isInited());

    m_glbase.getWinMan()->procEventQueue();
    EXPECT_FALSE(m_rend.isInited());
    EXPECT_EQ(m_glbase.getWinMan()->getNrWindows(), 1u);
}

TEST_F(GLRendererClassTest, ShowHide) {
    ASSERT_NO_FATAL_FAILURE(init());
    for (int i = 0; i < 2; i++) {
        m_rend.show();  // called on the main thread, so executed directly
        EXPECT_TRUE(m_rend.isOpen());
        m_rend.hide();
        EXPECT_FALSE(m_rend.isOpen());
    }
}

TEST_F(GLRendererClassTest, UpdateRunsDrawStepOnDrawThread) {
    ASSERT_NO_FATAL_FAILURE(init(false));
    std::atomic<int>             nrDraws = 0, nrCallbacks = 0;
    std::atomic<std::thread::id> drawId;
    m_rend.setStep(Draw, [&] {
        drawId = std::this_thread::get_id();
        ++nrDraws;
    });
    m_rend.setStep(Callbacks, [&] { ++nrCallbacks; });

    ASSERT_TRUE(waitFor([&] { return m_rend.getWin()->isInited(); }));  // draw thread did its first iteration
    for (int i = 1; i <= 3; i++) {
        m_rend.update();
        EXPECT_TRUE(waitFor([&] { return nrDraws >= i; })) << "iteration " << i;
    }
    EXPECT_NE(drawId.load(), std::this_thread::get_id());

    // iterate() without update() runs the callbacks step but not the draw step
    const int draws = nrDraws, cbs = nrCallbacks;
    m_rend.iterate();
    EXPECT_TRUE(waitFor([&] { return nrCallbacks > cbs; }));
    EXPECT_EQ(nrDraws, draws);
}

TEST_F(GLRendererClassTest, DrawReturnsWhetherToSwap) {
    // without a window, draw() only processes the steps
    TestRenderer r;
    EXPECT_FALSE(r.draw(0.0, 0.0, 0));
}

TEST_F(GLRendererClassTest, InitFromWinMan) {
    const auto win = m_glbase.getWinMan()->addWin(glWinPar{.createHidden = true, .shift = {50, 60}, .size = {200, 100}});
    ASSERT_NE(win, nullptr);

    TestRenderer r;
    r.initFromWinMan("fromWinMan", win);
    EXPECT_TRUE(r.isInited());
    EXPECT_EQ(r.getWin(), win);
    EXPECT_EQ(r.getStdQuad(), nullptr);  // no gl resources are created
    m_glbase.getWinMan()->removeWin(win, false);
}

}  // namespace ara::GLBaseUnitTest::GLRendererClassTest
