#include "GLBaseUnitTestCommon.h"
#include <WindowManagement/GLXNativeWindow.h>

#if defined(__linux__) && !defined(ARA_USE_GLES31)

namespace ara::GLBaseUnitTest::GLXNativeWindowTest {

using namespace std::chrono_literals;

class GLXNativeWindowTest : public GLBaseTest {
protected:
    void SetUp() override { m_dpy = XOpenDisplay(nullptr); ASSERT_NE(m_dpy, nullptr); }
    void TearDown() override { XCloseDisplay(m_dpy); }

    /// nrSamples 0: a config without multisampling always exists (create() doesn't fall back if none matches)
    static glWinPar par(bool hidden = true) {
        return glWinPar{.createHidden = hidden, .nrSamples = 0, .shift = {100, 100}, .size = kSize};
    }

    /// window attributes queried through an independent X connection
    XWindowAttributes attribs(GLXNativeWindow& w) const {
        XWindowAttributes a{};
        XSync(m_dpy, False);
        XGetWindowAttributes(m_dpy, *w.getWin(), &a);
        return a;
    }

    bool waitForMapState(GLXNativeWindow& w, int state) const {
        const auto end = std::chrono::steady_clock::now() + 2s;
        while (attribs(w).map_state != state) {
            if (std::chrono::steady_clock::now() > end) {
                return false;
            }
            std::this_thread::sleep_for(5ms);
        }
        return true;
    }

    static constexpr glm::ivec2 kSize{160, 120};
    Display*                    m_dpy = nullptr;
};

TEST_F(GLXNativeWindowTest, IsExtensionSupported) {
    struct Case {
        const char* list;
        const char* ext;
        bool        expected;
    };
    for (const auto& c : std::initializer_list<Case>{
             {"GLX_a GLX_b GLX_c", "GLX_b", true},
             {"GLX_a GLX_b GLX_c", "GLX_a", true},
             {"GLX_a GLX_b GLX_c", "GLX_c", true},
             {"GLX_a GLX_b_ext", "GLX_b", false},           // prefix only
             {"GLX_ARB_create_context_profile", "GLX_ARB_create_context", false},
             {"xGLX_b GLX_b", "GLX_b", true},               // substring match first, real match later
             {"GLX_a", "", false},                          // empty name
             {"GLX_a GLX_b", "GLX_a GLX_b", false},         // names with spaces are invalid
             {"", "GLX_a", false},
         }) {
        EXPECT_EQ(GLXNativeWindow::isExtensionSupported(c.list, c.ext), c.expected) << "'" << c.list << "' / '" << c.ext << "'";
    }
}

TEST_F(GLXNativeWindowTest, TimerIsMonotonic) {
    GLXNativeWindow w;
    EXPECT_EQ(w.getTimerFrequency(), 1000000u);
    const auto t0 = w.getTimerValue();
    std::this_thread::sleep_for(10ms);
    const auto dt = w.getTimerValue() - t0;
    EXPECT_GE(dt, 10000u);
    EXPECT_LT(dt, 1000000u);
}

TEST_F(GLXNativeWindowTest, WithoutDisplayEverythingIsANoOp) {
    GLXNativeWindow w;
    double timeout = 0.01;
    EXPECT_FALSE(w.waitForEvent(&timeout));
    EXPECT_FALSE(w.waitForVisibilityNotify());
    w.open();
    EXPECT_FALSE(w.isOpen());
    w.close();
    w.destroy();
}

TEST_F(GLXNativeWindowTest, CreateHiddenHasRequestedGeometry) {
    GLXNativeWindow w;
    ASSERT_TRUE(w.create(par()));
    EXPECT_NE(w.getGlxCtx(), nullptr);
    EXPECT_FALSE(w.isOpen());

    const auto a = attribs(w);
    EXPECT_EQ(a.map_state, IsUnmapped);
    EXPECT_EQ(glm::ivec2(a.width, a.height), kSize);
    EXPECT_TRUE(a.override_redirect);  // undecorated
}

TEST_F(GLXNativeWindowTest, DecoratedWindowIsManaged) {
    GLXNativeWindow w;
    auto            gp = par();
    gp.decorated       = true;
    ASSERT_TRUE(w.create(gp));
    EXPECT_FALSE(attribs(w).override_redirect);
}

// BUG: create() never sets m_widthVirt/m_heightVirt/m_offsX/m_offsY, so the getters always return 0
TEST_F(GLXNativeWindowTest, DISABLED_GettersReturnCreateParameters) {
    GLXNativeWindow w;
    ASSERT_TRUE(w.create(par()));
    EXPECT_EQ(w.getWidth(), static_cast<uint32_t>(kSize.x));
    EXPECT_EQ(w.getHeight(), static_cast<uint32_t>(kSize.y));
    EXPECT_EQ(w.getPosX(), 100u);
    EXPECT_EQ(w.getPosY(), 100u);
}

// BUG: create() maps the window when createHidden is false, but isOpen() still returns false
TEST_F(GLXNativeWindowTest, DISABLED_CreateVisibleIsOpen) {
    GLXNativeWindow w;
    ASSERT_TRUE(w.create(par(false)));
    EXPECT_TRUE(w.isOpen());
}

TEST_F(GLXNativeWindowTest, OpenCloseRoundTrip) {
    GLXNativeWindow w;
    ASSERT_TRUE(w.create(par()));
    for (int i = 0; i < 2; i++) {
        w.requestOpen(true);
        EXPECT_TRUE(w.getRequestOpen());
        w.open();
        EXPECT_TRUE(w.isOpen());
        EXPECT_FALSE(w.getRequestOpen());  // open resets the request
        EXPECT_TRUE(waitForMapState(w, IsViewable));

        w.requestClose(true);
        w.close();
        EXPECT_FALSE(w.isOpen());
        EXPECT_FALSE(w.getRequestClose());
        EXPECT_TRUE(waitForMapState(w, IsUnmapped));
    }
}

TEST_F(GLXNativeWindowTest, WaitForEventTimesOutWithoutEvents) {
    GLXNativeWindow w;
    ASSERT_TRUE(w.create(par()));
    double     timeout = 0.05;
    const auto t0      = std::chrono::steady_clock::now();
    EXPECT_FALSE(w.waitForEvent(&timeout));
    EXPECT_LE(timeout, 0.0);
    EXPECT_GE(std::chrono::steady_clock::now() - t0, 40ms);
}

TEST_F(GLXNativeWindowTest, RendersIntoOwnContext) {
    GLXNativeWindow w;
    ASSERT_TRUE(w.create(par()));
    w.open();
    w.makeCurrent();
    ASSERT_EQ(glXGetCurrentContext(), w.getGlxCtx());
    ASSERT_TRUE(initGLEW());

    GLint major = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    EXPECT_GE(major, 3);

    glViewport(0, 0, kSize.x, kSize.y);
    glClearColor(0.f, 0.f, 1.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    EXPECT_EQ(readPixel({kSize.x / 2, kSize.y / 2}), kBluePx);
    w.swap();

    w.destroy();
    EXPECT_EQ(glXGetCurrentContext(), nullptr);
    w.destroy();  // second destroy is a no-op
}

TEST_F(GLXNativeWindowTest, SharedContextSeesObjects) {
    GLXNativeWindow w1, w2;
    ASSERT_TRUE(w1.create(par()));
    w1.makeCurrent();
    ASSERT_TRUE(initGLEW());
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glFinish();

    auto gp      = par();
    gp.shareCont = w1.getGlxCtx();
    ASSERT_TRUE(w2.create(gp));
    w2.makeCurrent();
    EXPECT_TRUE(glIsTexture(tex));
    glDeleteTextures(1, &tex);
}

}  // namespace ara::GLBaseUnitTest::GLXNativeWindowTest

#endif
