#include "GLBaseUnitTestCommon.h"

// GLFWWindow beyond plain creation (see CreateWindow.cpp, NativeWindow.cpp, ThreadedWindow.cpp)

namespace ara::GLBaseUnitTest::GLFWWindowTest {

using namespace std::chrono_literals;

/// polls glfw events until pred() is true or the timeout elapsed. X11 window changes are asynchronous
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

class GLFWWindowTest : public GLBaseTest {
protected:
    void create(glWinPar gp = {}) {
        gp.shift = {100, 100};
        gp.size  = kSize;
        ASSERT_NO_FATAL_FAILURE(createWindow(gp));
    }

    int attrib(int a) const { return glfwGetWindowAttrib(m_win.getCtx(), a); }

    static constexpr glm::ivec2 kSize{320, 240};
};

TEST_F(GLFWWindowTest, CreatedWithRequestedSize) {
    ASSERT_NO_FATAL_FAILURE(create());
    EXPECT_TRUE(m_win.isOpen());
    EXPECT_TRUE(attrib(GLFW_VISIBLE));
    EXPECT_TRUE(waitFor([&] { return m_win.getSize() == kSize; })) << glm::to_string(m_win.getSize());
    EXPECT_EQ(m_win.getWidthReal(), static_cast<uint32_t>(kSize.x));  // content scale is 1 without scaleToMonitor
    EXPECT_EQ(m_win.getContentScale(), glm::vec2(1.f));
    EXPECT_TRUE(m_win.getCtx());
    EXPECT_EQ(m_win.getWin(), m_win.getCtx());
}

TEST_F(GLFWWindowTest, CreateHiddenIsNotVisible) {
    ASSERT_NO_FATAL_FAILURE(create({.createHidden = true}));
    EXPECT_FALSE(m_win.isOpen());
    EXPECT_FALSE(attrib(GLFW_VISIBLE));
}

TEST_F(GLFWWindowTest, HideOpenRoundTrip) {
    ASSERT_NO_FATAL_FAILURE(create());
    for (int i = 0; i < 3; i++) {
        m_win.hide();
        EXPECT_FALSE(m_win.isOpen());
        EXPECT_FALSE(attrib(GLFW_VISIBLE));
        m_win.open();
        EXPECT_TRUE(m_win.isOpen());
        EXPECT_TRUE(attrib(GLFW_VISIBLE));
    }
}

TEST_F(GLFWWindowTest, SetSizeRoundTripFiresSizeCallback) {
    ASSERT_NO_FATAL_FAILURE(create());
    glm::ivec2 cbSize{};
    m_win.setWindowSizeCb([&](int w, int h) { cbSize = {w, h}; });

    for (const auto size : {glm::ivec2{400, 300}, glm::ivec2{200, 150}, kSize}) {
        m_win.setSize(size.x, size.y);
        EXPECT_EQ(m_win.getWidth(), static_cast<uint32_t>(size.x));  // stored immediately
        EXPECT_TRUE(waitFor([&] { return cbSize == size; })) << glm::to_string(cbSize);
        EXPECT_EQ(m_win.getSize(), size);
    }
}

TEST_F(GLFWWindowTest, ResizeRoundTrip) {
    ASSERT_NO_FATAL_FAILURE(create());
    for (const auto size : {glm::ivec2{500, 100}, glm::ivec2{100, 500}}) {
        m_win.resize(size.x, size.y);
        EXPECT_EQ(m_win.getWidth(), static_cast<uint32_t>(size.x));
        EXPECT_EQ(m_win.getHeight(), static_cast<uint32_t>(size.y));
        EXPECT_TRUE(waitFor([&] { return m_win.getSize() == size; })) << glm::to_string(m_win.getSize());
    }
}

TEST_F(GLFWWindowTest, SetPositionRoundTrip) {
    ASSERT_NO_FATAL_FAILURE(create());
    for (const auto pos : {glm::ivec2{200, 150}, glm::ivec2{120, 300}}) {
        m_win.setPosition(pos.x, pos.y);
        EXPECT_EQ(m_win.getPosX(), static_cast<uint32_t>(pos.x));  // stored immediately
        EXPECT_TRUE(waitFor([&] { return m_win.getPosition() == pos; })) << glm::to_string(m_win.getPosition());
    }
}

TEST_F(GLFWWindowTest, FramebufferMatchesWindowSize) {
    ASSERT_NO_FATAL_FAILURE(create());
    m_win.setSize(300, 200);
    ASSERT_TRUE(waitFor([&] { return m_win.getSize() == glm::ivec2{300, 200}; }));
    glm::ivec2 fb{};
    glfwGetFramebufferSize(m_win.getCtx(), &fb.x, &fb.y);
    EXPECT_EQ(fb, glm::ivec2(300, 200));
}

TEST_F(GLFWWindowTest, CloseSetsShouldClose) {
    ASSERT_NO_FATAL_FAILURE(create());
    EXPECT_FALSE(glfwWindowShouldClose(m_win.getCtx()));
    m_win.close();
    EXPECT_FALSE(m_win.isOpen());
    EXPECT_TRUE(glfwWindowShouldClose(m_win.getCtx()));
}

TEST_F(GLFWWindowTest, MakeCurrent) {
    ASSERT_NO_FATAL_FAILURE(create());
    GLFWWindow::makeNoneCurrent();
    EXPECT_EQ(glfwGetCurrentContext(), nullptr);
    m_win.makeCurrent();
    EXPECT_EQ(glfwGetCurrentContext(), m_win.getCtx());
#if defined(_WIN32) || (defined(__linux__) && !defined(ARA_USE_GLES31))
    EXPECT_EQ(m_win.getNativeCtx(), GLBase::getGLCtx().ctx);  // native handle is only set for WGL and GLX
#endif
}

/// glfw callbacks can't be triggered from outside, but the ones installed by GLFWWindow::init can be retrieved
/// (glfwSet...Callback returns the previous one) and called the way glfw would
TEST_F(GLFWWindowTest, GlfwHidCallbacksAreRoutedToWindowCallbacks) {
    ASSERT_NO_FATAL_FAILURE(create());
    const auto ctx = m_win.getCtx();
    std::vector<std::string> log;

    m_win.addKeyCb([&](int k, int s, int a, int m) { log.emplace_back(std::format("key {} {} {} {}", k, s, a, m)); });
    m_win.setCharCb([&](int c) { log.emplace_back(std::format("char {}", c)); });
    m_win.setMouseButtonCb([&](int b, int a, int m) { log.emplace_back(std::format("button {} {} {}", b, a, m)); });
    m_win.setMouseCursorCb([&](double x, double y) { log.emplace_back(std::format("cursor {} {}", x, y)); });
    m_win.setScrollCb([&](double x, double y) { log.emplace_back(std::format("scroll {} {}", x, y)); });
    m_win.setWindowMaximizeCb([&](int f) { log.emplace_back(std::format("max {}", f)); });
    m_win.setWindowIconfifyCb([&](int f) { log.emplace_back(std::format("iconify {}", f)); });
    m_win.setWindowFocusCb([&](int f) { log.emplace_back(std::format("focus {}", f)); });
    m_win.setCloseCb([&] { log.emplace_back("close"); });
    m_win.setWindowSizeCb([&](int w, int h) { log.emplace_back(std::format("size {} {}", w, h)); });

    // take each installed callback, call it and put it back
    auto call = [&](auto setter, auto... args) {
        const auto cb = setter(ctx, nullptr);
        ASSERT_TRUE(cb);
        cb(ctx, args...);
        setter(ctx, cb);
    };
    call(glfwSetKeyCallback, GLFW_KEY_A, 38, GLFW_PRESS, GLFW_MOD_SHIFT);
    call(glfwSetCharCallback, 97u);
    call(glfwSetMouseButtonCallback, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
    call(glfwSetCursorPosCallback, 10.5, 20.0);
    call(glfwSetScrollCallback, 0.0, -1.0);
    call(glfwSetWindowMaximizeCallback, 1);
    call(glfwSetWindowIconifyCallback, 0);
    call(glfwSetWindowFocusCallback, 1);
    call(glfwSetWindowCloseCallback);
    call(glfwSetWindowSizeCallback, 111, 222);

    EXPECT_EQ(log, (std::vector<std::string>{"key 65 38 1 1", "char 97", "button 0 0 0", "cursor 10.5 20", "scroll 0 -1",
                                             "max 1", "iconify 0", "focus 1", "close", "size 111 222"}));
    EXPECT_EQ(m_win.getWidth(), 111u);  // onWindowSize stores the new size
    EXPECT_EQ(m_win.getHeight(), 222u);
}

TEST_F(GLFWWindowTest, NoHidCallbacksInstalledWhenHidExtern) {
    ASSERT_NO_FATAL_FAILURE(create({.hidExtern = true}));
    EXPECT_EQ(glfwSetKeyCallback(m_win.getCtx(), nullptr), nullptr);
    EXPECT_EQ(glfwGetWindowUserPointer(m_win.getCtx()), nullptr);
}

TEST_F(GLFWWindowTest, BlockHid) {
    ASSERT_NO_FATAL_FAILURE(create());
    int nrKeys = 0;
    m_win.addKeyCb([&](int, int, int, int) { ++nrKeys; });
    m_win.setBlockHid(true);
    EXPECT_TRUE(m_win.isHidBlocked());
    m_win.onKey(1, 1, 1, 1);
    m_win.setBlockHid(false);
    m_win.onKey(1, 1, 1, 1);
    EXPECT_EQ(nrKeys, 1);
}

TEST_F(GLFWWindowTest, MonitorInfo) {
    ASSERT_NO_FATAL_FAILURE(create());
    const auto nrMon = m_win.getNrMonitors();
    ASSERT_GE(nrMon, 1);
    EXPECT_EQ(m_win.getVideoModes().size(), static_cast<size_t>(nrMon));
    EXPECT_EQ(m_win.getMonitorOffsets().size(), static_cast<size_t>(nrMon));
    EXPECT_EQ(m_win.getMonitorScales().size(), static_cast<size_t>(nrMon));
    EXPECT_EQ(m_win.getVideoModes().size(), static_cast<size_t>(nrMon));  // repeated calls don't add entries
    EXPECT_EQ(m_win.getMonitor(0), glfwGetPrimaryMonitor());

    const auto mode = glfwGetVideoMode(m_win.getMonitor(0));
    EXPECT_EQ(m_win.getMonitorWidth(), static_cast<unsigned>(mode->width));
    EXPECT_EQ(m_win.getMonitorHeight(), static_cast<unsigned>(mode->height));

    const auto& wa = m_win.getWorkArea();
    EXPECT_GT(wa.z, wa.x);
    EXPECT_GT(wa.w, wa.y);

    const auto dpi = GLFWWindow::getDpi();
    EXPECT_GT(dpi.x, 0.f);
    EXPECT_GT(dpi.y, 0.f);
}

// BUG: getVideoModes() checks m_monOffsets instead of m_modes, so without doInit every call appends all monitors again
TEST_F(GLFWWindowTest, DISABLED_VideoModesWithoutDoInitAreNotDuplicated) {
    ASSERT_TRUE(glfwInit());
    ASSERT_NO_FATAL_FAILURE(create({.doInit = false}));
    m_win.getVideoModes();
    EXPECT_EQ(m_win.getVideoModes().size(), static_cast<size_t>(m_win.getNrMonitors()));
}

// BUG: GLFWWindow::init always passes "" to glfwCreateWindow and ignores glWinPar::title
TEST_F(GLFWWindowTest, DISABLED_TitleIsApplied) {
    ASSERT_NO_FATAL_FAILURE(create({.title = "MyTitle"}));
    EXPECT_STREQ(glfwGetWindowTitle(m_win.getCtx()), "MyTitle");
}

TEST_F(GLFWWindowTest, CircularMouseCursor) {
    ASSERT_NO_FATAL_FAILURE(create());
    EXPECT_EQ(GLFWWindow::createCircularMouseCursor(0, glm::vec4{1.f}), nullptr);
    EXPECT_EQ(GLFWWindow::createCircularMouseCursor(-3, glm::vec4{1.f}), nullptr);

    const auto cursor = GLFWWindow::createCircularMouseCursor(8, glm::vec4{1.f});
    ASSERT_NE(cursor, nullptr);
    m_win.setMouseCursorIcon(cursor, WinMouseIcon::crossHair);
    m_win.setMouseCursor(WinMouseIcon::crossHair);
    m_win.setMouseCursor(WinMouseIcon::arrow);
    glfwDestroyCursor(cursor);
}

TEST_F(GLFWWindowTest, DrawThreadDrawsOnIterateAndExecutesGlCb) {
    ASSERT_NO_FATAL_FAILURE(create());
    std::atomic<int>             nrDraws = 0;
    std::atomic<std::thread::id> drawThreadId;
    std::atomic<bool>            ctxCurrent = false, closeCbCalled = false;

    m_win.setOnCloseCb([&] { closeCbCalled = true; });
    GLFWWindow::makeNoneCurrent();  // the draw thread makes the context current
    m_win.startDrawThread([&](double, double, int) {
        drawThreadId = std::this_thread::get_id();
        ctxCurrent   = glfwGetCurrentContext() == m_win.getCtx();
        ++nrDraws;
        return true;
    });

    ASSERT_TRUE(waitFor([&] { return m_win.isInited() && nrDraws >= 1; }));
    EXPECT_TRUE(m_win.isRunning());
    EXPECT_NE(drawThreadId.load(), std::this_thread::get_id());
    EXPECT_TRUE(ctxCurrent);

    // event based loop: every iterate() triggers a new frame
    const int before = nrDraws;
    m_win.iterate();
    EXPECT_TRUE(waitFor([&] { return nrDraws > before; }));

    // gl callbacks are executed on the draw thread
    std::atomic<std::thread::id> cbThreadId;
    m_win.setGlCb([&] { cbThreadId = std::this_thread::get_id(); });
    EXPECT_TRUE(waitFor([&] { return cbThreadId.load() == drawThreadId.load(); }));

    m_win.stopDrawThread();
    EXPECT_FALSE(m_win.isRunning());
    EXPECT_TRUE(closeCbCalled);
}

TEST_F(GLFWWindowTest, DrawCallsDrawFuncAndSetsViewport) {
    ASSERT_NO_FATAL_FAILURE(create());
    m_win.setDrawFunc([](double, double, int) {
        glClearColor(1.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        EXPECT_EQ(readPixel({1, 1}), kRedPx);
        return false;  // no swap
    });
    m_win.draw();

    std::array<GLint, 4> vp{};
    glGetIntegerv(GL_VIEWPORT, vp.data());
    EXPECT_EQ(vp, (std::array<GLint, 4>{0, 0, kSize.x, kSize.y}));
}

}  // namespace ara::GLBaseUnitTest::GLFWWindowTest
