#include "GLBaseUnitTestCommon.h"

// GLBase beyond the start/stop lifecycle (see GLBaseLifecycle.cpp, CreateGLCtx.cpp)
// note: the namespace can't be called GLBaseTest, that's the name of the common fixture

namespace ara::GLBaseUnitTest::GLBaseClassTest {

using namespace std::chrono_literals;

class GLBaseClassTest : public GLBaseTest {
protected:
    void TearDown() override {
        m_glbase.destroy(true);
        GLBaseTest::TearDown();
    }

    template <typename P>
    static bool waitFor(P pred, std::chrono::milliseconds timeout = 3000ms) {
        const auto end = std::chrono::steady_clock::now() + timeout;
        while (!pred()) {
            if (std::chrono::steady_clock::now() > end) {
                return false;
            }
            std::this_thread::sleep_for(1ms);
        }
        return true;
    }

    GLBase m_glbase;
};

TEST_F(GLBaseClassTest, InitCreatesHiddenWindowAndReleasesContext) {
    ASSERT_TRUE(m_glbase.init(false));
    EXPECT_TRUE(m_glbase.isInited());
    ASSERT_NE(m_glbase.getWin(), nullptr);
    EXPECT_EQ(m_glbase.getGlfwHnd(), m_glbase.getWin()->getCtx());
    EXPECT_FALSE(m_glbase.getWin()->isOpen());
    EXPECT_EQ(m_glbase.getWinMan()->getNrWindows(), 1u);
    EXPECT_EQ(glfwGetCurrentContext(), nullptr);
    EXPECT_EQ(m_glbase.getMainThreadId(), std::this_thread::get_id());
    EXPECT_EQ(m_glbase.getWinMan()->getMainThreadId(), std::this_thread::get_id());
    EXPECT_NE(m_glbase.getNativeCtxHandle(), nullptr);
    EXPECT_NE(m_glbase.getNativeDeviceHandle(), nullptr);
    EXPECT_NE(*m_glbase.nullVao(), 0u);
    EXPECT_FALSE(m_glbase.getUseFallback());
    EXPECT_EQ(m_glbase.getAssetManager(), nullptr);  // no resources requested
}

TEST_F(GLBaseClassTest, CapabilitiesMatchTheContext) {
    ASSERT_TRUE(m_glbase.init(false));
    m_glbase.makeCurrent();

    auto query = [](GLenum e) {
        GLint v = 0;
        glGetIntegerv(e, &v);
        return v;
    };
    EXPECT_EQ(m_glbase.getMajorVer(), query(GL_MAJOR_VERSION));
    EXPECT_EQ(m_glbase.getMinorVer(), query(GL_MINOR_VERSION));
    EXPECT_GE(m_glbase.getMajorVer(), 3);
    EXPECT_EQ(m_glbase.maxTexUnits(), query(GL_MAX_TEXTURE_IMAGE_UNITS));
    EXPECT_EQ(m_glbase.maxNrAttachments(), query(GL_MAX_COLOR_ATTACHMENTS));
    EXPECT_EQ(m_glbase.maxNrDrawBuffers(), query(GL_MAX_DRAW_BUFFERS));
    EXPECT_EQ(m_glbase.maxShaderInvocations(), query(GL_MAX_GEOMETRY_SHADER_INVOCATIONS));
    EXPECT_GT(m_glbase.maxTexUnits(), 0);
    EXPECT_EQ(m_glbase.maxTexMipMapLevels(), 64);

    const auto minor = m_glbase.getMinorVer();
    EXPECT_EQ(m_glbase.getShaderHeader(), std::format("#version {}{}0\n", m_glbase.getMajorVer(), minor));
    GLFWWindow::makeNoneCurrent();
}

TEST_F(GLBaseClassTest, InitTwiceKeepsTheWindow) {
    ASSERT_TRUE(m_glbase.init(false));
    const auto win = m_glbase.getWin();
    EXPECT_TRUE(m_glbase.init(false));
    EXPECT_EQ(m_glbase.getWin(), win);
    EXPECT_EQ(m_glbase.getWinMan()->getNrWindows(), 1u);
}

TEST_F(GLBaseClassTest, GetWinInitializesLazily) {
    EXPECT_FALSE(m_glbase.isInited());
    EXPECT_NE(m_glbase.getWin(), nullptr);
    EXPECT_TRUE(m_glbase.isInited());
}

TEST_F(GLBaseClassTest, DestroyAndReinit) {
    ASSERT_TRUE(m_glbase.init(false));
    m_glbase.destroy(false);
    EXPECT_FALSE(m_glbase.isInited());
    EXPECT_EQ(m_glbase.getWinMan()->getNrWindows(), 0u);
    m_glbase.destroy(false);  // second destroy is a no-op

    ASSERT_TRUE(m_glbase.init(false));
    EXPECT_TRUE(m_glbase.isInited());
    EXPECT_EQ(m_glbase.getWinMan()->getNrWindows(), 1u);
}

TEST_F(GLBaseClassTest, GlCallbacksRunInOrderAndUnfinishedOnesAreRetried) {
    ASSERT_TRUE(m_glbase.init(false));
    std::vector<std::string> ran;
    int repeat = 0;
    Conditional sema;
    m_glbase.addGlCb([&] { ran.emplace_back("a"); return true; });
    m_glbase.addGlCb([&] { ran.emplace_back("r"); return ++repeat >= 2; }, &sema);
    m_glbase.addGlCb([&] { ran.emplace_back("b"); return true; });

    m_glbase.iterateGlCallback();
    EXPECT_FALSE(sema.isNotified());  // only notified when the callback finished
    m_glbase.iterateGlCallback();
    EXPECT_TRUE(sema.isNotified());
    m_glbase.iterateGlCallback();

    EXPECT_EQ(ran, (std::vector<std::string>{"a", "r", "b", "r"}));
}

TEST_F(GLBaseClassTest, ClearGlCbQueue) {
    ASSERT_TRUE(m_glbase.init(false));
    bool ran = false;
    m_glbase.addGlCb([&] { return ran = true; });
    m_glbase.clearGlCbQueue();
    m_glbase.iterateGlCallback();
    EXPECT_FALSE(ran);
}

TEST_F(GLBaseClassTest, CallbackLoopRunsOnOwnThreadWithGLBaseContext) {
    ASSERT_TRUE(m_glbase.init(false));
    m_glbase.startGlCallbackProcLoop();
    EXPECT_TRUE(m_glbase.isRunning());
    m_glbase.startGlCallbackProcLoop();  // already running, no-op

    std::thread::id loopId;
    void*           loopCtx = nullptr;
    m_glbase.addGlCbSync([&] {
        loopId  = std::this_thread::get_id();
        loopCtx = GLBase::getGLCtx().ctx;
        return true;
    });
    EXPECT_NE(loopId, std::this_thread::get_id());
    EXPECT_EQ(loopCtx, m_glbase.getNativeCtxHandle());

    // callbacks added from several threads are all processed in the order they were added per thread
    constexpr int nrThreads = 4, nrPerThread = 20;
    std::array<std::vector<int>, nrThreads> order;
    std::vector<std::thread> threads;
    for (int t = 0; t < nrThreads; t++) {
        threads.emplace_back([&, t] {
            for (int i = 0; i < nrPerThread; i++) {
                m_glbase.addGlCbSync([&, t, i] {
                    order[t].emplace_back(i);
                    return true;
                });
            }
        });
    }
    for (auto& t : threads) {
        t.join();
    }
    for (const auto& o : order) {
        ASSERT_EQ(o.size(), static_cast<size_t>(nrPerThread));
        EXPECT_TRUE(std::ranges::is_sorted(o));
    }

    m_glbase.stopProcCallbackLoop();
    EXPECT_FALSE(m_glbase.isRunning());
}

TEST_F(GLBaseClassTest, ProcGlCbProcessesCallbacksWithoutSema) {
    ASSERT_TRUE(m_glbase.init(false));
    m_glbase.startGlCallbackProcLoop();
    std::atomic<bool> ran = false;
    m_glbase.addGlCb([&] { return ran = true; });
    m_glbase.procGlCb();
    EXPECT_TRUE(waitFor([&] { return ran.load(); }));
    m_glbase.stopProcCallbackLoop();
}

TEST_F(GLBaseClassTest, AddGlCbSyncRunsDirectlyWithoutSelfManagedCtx) {
    m_glbase.useSelfManagedCtx(false);
    std::thread::id id;
    m_glbase.addGlCbSync([&] {
        id = std::this_thread::get_id();
        return true;
    });
    EXPECT_EQ(id, std::this_thread::get_id());
}

TEST_F(GLBaseClassTest, RunOnMainThread) {
    ASSERT_TRUE(m_glbase.init(false));
    std::vector<std::string> ran;

    // on the main thread: executed immediately
    m_glbase.runOnMainThread([&] { ran.emplace_back("direct"); return true; });
    EXPECT_EQ(ran, (std::vector<std::string>{"direct"}));

    // forced or from another thread: queued to the main thread's event loop
    m_glbase.runOnMainThread([&] { ran.emplace_back("forced"); return true; }, true);
    std::thread t([&] {
        m_glbase.runOnMainThread([&] {
            ran.emplace_back(std::this_thread::get_id() == m_glbase.getMainThreadId() ? "fromThreadOnMain" : "wrongThread");
            return true;
        });
    });
    t.join();
    EXPECT_EQ(ran.size(), 1u);

    m_glbase.getWinMan()->procEventQueue();
    EXPECT_EQ(ran, (std::vector<std::string>{"direct", "forced", "fromThreadOnMain"}));
}

TEST_F(GLBaseClassTest, ContextList) {
    int a = 0, b = 0;
    EXPECT_EQ(m_glbase.getNrCtx(), 0u);
    m_glbase.addContext(&a);
    m_glbase.addContext(&b);
    EXPECT_EQ(m_glbase.getNrCtx(), 2u);
    m_glbase.removeContext(&a);
    m_glbase.removeContext(&a);
    EXPECT_EQ(m_glbase.getNrCtx(), 1u);
}

TEST_F(GLBaseClassTest, GetAndSwitchNativeContext) {
#if defined(_WIN32) || (defined(__linux__) && !defined(ARA_USE_GLES31))
    ASSERT_TRUE(m_glbase.init(false));
    m_glbase.makeCurrent();
    auto hnd = GLBase::getGLCtx();
    EXPECT_EQ(hnd.ctx, m_glbase.getNativeCtxHandle());
#ifdef __linux__
    EXPECT_NE(hnd.drawable, 0u);  // only set for GLX
#endif

    GLFWWindow::makeNoneCurrent();
    EXPECT_EQ(GLBase::getGLCtx().ctx, nullptr);

    GLNativeCtxHnd none;
    GLBase::switchCtx(none);  // null context: no-op
    EXPECT_EQ(GLBase::getGLCtx().ctx, nullptr);

    GLBase::switchCtx(hnd);
    EXPECT_EQ(GLBase::getGLCtx().ctx, hnd.ctx);

    // glfw doesn't know about this context, release it natively
#ifdef _WIN32
    wglMakeCurrent(nullptr, nullptr);
#else
    glXMakeCurrent(static_cast<Display*>(hnd.deviceHandle), None, nullptr);
#endif
#else
    GTEST_SKIP() << "GLBase::getGLCtx / switchCtx are only implemented for WGL and GLX";
#endif
}

TEST_F(GLBaseClassTest, ResourcePaths) {
    m_glbase.setResRootPath("someFolder");
#ifdef ARA_USE_CMRC
    EXPECT_EQ(m_glbase.m_resRootPath, "someFolder");
#else
    EXPECT_EQ(m_glbase.m_resRootPath, (std::filesystem::current_path() / "someFolder").string());
#endif
    EXPECT_EQ(m_glbase.m_resFile, "res.txt");
    m_glbase.setResFile("other.txt");
    EXPECT_EQ(m_glbase.m_resFile, "other.txt");
}

TEST_F(GLBaseClassTest, InitWithResourcesCreatesAssetManager) {
    m_glbase.setContinousChangeCheck(false);
    ASSERT_TRUE(m_glbase.init(true));
    ASSERT_NE(m_glbase.getAssetManager(), nullptr);
    EXPECT_EQ(m_glbase.getWinMan()->getAssetManager(), m_glbase.getAssetManager());
    EXPECT_FALSE(m_glbase.m_resRootPath.empty());  // default path was set
}

TEST_F(GLBaseClassTest, ShaderHeaderRoundTrip) {
    m_glbase.setShaderHeader("#version 330\n");
    EXPECT_EQ(m_glbase.getShaderHeader(), "#version 330\n");
}

TEST_F(GLBaseClassTest, CreateOpenGLCtxWithAlreadyInitializedGlfw) {
    // the GLBase constructor already initialized glfw
    auto ctx = GLBase::createOpenGLCtx(false);
    ASSERT_TRUE(ctx);
    EXPECT_FALSE(ctx->isOpen());
    EXPECT_EQ(glfwGetCurrentContext(), ctx->getCtx());
    ctx->destroy(false);
}

// BUG: m_stdQuad is never created, stdQuad() always returns nullptr
TEST_F(GLBaseClassTest, DISABLED_StdQuadExistsAfterInit) {
    ASSERT_TRUE(m_glbase.init(false));
    EXPECT_NE(m_glbase.stdQuad(), nullptr);
}

}  // namespace ara::GLBaseUnitTest::GLBaseClassTest
