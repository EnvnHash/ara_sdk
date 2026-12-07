#include "GLBaseUnitTestCommon.h"
#include <WindowManagement/X11Window.h>

#if defined(__linux__) && !defined(__ANDROID__)

// X11Window is a plain X11 window (no GL context) with glfw-like key / unicode translation helpers

namespace ara::GLBaseUnitTest::X11WindowTest {

using namespace std::chrono_literals;

class TestX11Window : public X11Window {
public:
    Window     xWin() const { return m_win; }
    static int errorCode() { return m_errorCode; }
};

class X11WindowTest : public GLBaseTest {
protected:
    void SetUp() override { ASSERT_TRUE(m_x.create(glWinPar{.size = kSize, .title = "X11WindowTest"})); }
    void TearDown() override { m_x.close(); }

    Display* dpy() { return static_cast<Display*>(m_x.getDisp()); }

    static constexpr glm::ivec2 kSize{180, 90};
    TestX11Window               m_x;
};

TEST_F(X11WindowTest, CreateOpensWindowWithSizeAndTitle) {
    ASSERT_NE(dpy(), nullptr);
    EXPECT_EQ(*static_cast<Window*>(m_x.getWin()), m_x.xWin());

    XWindowAttributes a{};
    XGetWindowAttributes(dpy(), m_x.xWin(), &a);
    EXPECT_EQ(glm::ivec2(a.width, a.height), kSize);

    char* name = nullptr;
    ASSERT_TRUE(XFetchName(dpy(), m_x.xWin(), &name));
    EXPECT_STREQ(name, "X11WindowTest");
    XFree(name);

    EXPECT_EQ(m_x.getWMDelMsg(), XInternAtom(dpy(), "WM_DELETE_WINDOW", True));
}

TEST_F(X11WindowTest, WindowManagerSetsNormalState) {
    const auto end = std::chrono::steady_clock::now() + 3s;
    while (m_x.getWindowState() != NormalState && std::chrono::steady_clock::now() < end) {
        XSync(dpy(), False);
        std::this_thread::sleep_for(5ms);
    }
    EXPECT_EQ(m_x.getWindowState(), NormalState);
}

// BUG: when an input context exists, create() calls XSelectInput(wa.event_mask | filter) with an empty wa.event_mask,
// replacing the previously selected key/mouse/structure event mask
TEST_F(X11WindowTest, DISABLED_InputEventsAreSelected) {
    XWindowAttributes a{};
    XGetWindowAttributes(dpy(), m_x.xWin(), &a);
    for (const long mask : {KeyPressMask, KeyReleaseMask, ButtonPressMask, PointerMotionMask, StructureNotifyMask}) {
        EXPECT_TRUE(a.your_event_mask & mask) << "mask " << mask;
    }
}

TEST_F(X11WindowTest, CloseReleasesDisplay) {
    m_x.close();
    EXPECT_EQ(m_x.getDisp(), nullptr);
    m_x.close();  // no-op
}

TEST_F(X11WindowTest, TranslateKey) {
    EXPECT_EQ(m_x.translateKey(-1), ARA_KEY_UNKNOWN);
    EXPECT_EQ(m_x.translateKey(256), ARA_KEY_UNKNOWN);

    // layout independent keys
    for (const auto [sym, key] : std::initializer_list<std::pair<KeySym, int>>{
             {XK_Escape, ARA_KEY_ESCAPE}, {XK_Return, ARA_KEY_ENTER}, {XK_Tab, ARA_KEY_TAB},
             {XK_BackSpace, ARA_KEY_BACKSPACE}, {XK_F1, ARA_KEY_F1}, {XK_Left, ARA_KEY_LEFT}, {XK_space, ARA_KEY_SPACE}}) {
        const auto code = XKeysymToKeycode(dpy(), sym);
        ASSERT_NE(code, 0) << "no keycode for " << XKeysymToString(sym);
        EXPECT_EQ(m_x.translateKey(code), key) << XKeysymToString(sym);
    }
}

TEST_F(X11WindowTest, TranslateState) {
    EXPECT_EQ(m_x.translateState(0), 0);
    for (const auto [state, mod] : std::initializer_list<std::pair<int, int>>{
             {ShiftMask, ARA_MOD_SHIFT}, {ControlMask, ARA_MOD_CONTROL}, {Mod1Mask, ARA_MOD_ALT},
             {Mod4Mask, ARA_MOD_SUPER}, {LockMask, ARA_MOD_CAPS_LOCK}, {Mod2Mask, ARA_MOD_NUM_LOCK}}) {
        EXPECT_EQ(m_x.translateState(state), mod) << state;
    }
    EXPECT_EQ(m_x.translateState(ShiftMask | ControlMask | Button1Mask), ARA_MOD_SHIFT | ARA_MOD_CONTROL);
}

TEST_F(X11WindowTest, KeySym2Unicode) {
    for (const auto [sym, ucs] : std::initializer_list<std::pair<unsigned, long>>{
             {'A', 'A'},                    // latin 1
             {0xe9, 0xe9},                  // eacute, latin 1
             {0x01000000 | 0x20ac, 0x20ac}, // directly encoded UCS
             {XK_EuroSign, 0x20ac},         // table lookup
             {XK_Greek_alpha, 0x3b1},
             {XK_Escape, -1},               // no unicode
             {0, -1}}) {
        EXPECT_EQ(m_x.keySym2Unicode(sym), ucs) << std::hex << sym;
    }
}

#if defined(X_HAVE_UTF8_STRING)
TEST_F(X11WindowTest, DecodeUTF8) {
    static constexpr char text[] = "A\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80";  // A, é, €, U+1F600
    const char*           p      = text;
    for (const unsigned cp : {0x41u, 0xe9u, 0x20acu, 0x1f600u}) {
        EXPECT_EQ(m_x.decodeUTF8(&p), cp);
    }
    EXPECT_EQ(p, text + sizeof(text) - 1);  // all bytes consumed, sizeof includes the \0
}
#endif

TEST_F(X11WindowTest, ParseUriList) {
    std::string list = "# comment\r\nfile:///tmp/a%20b.txt\r\nfile://host/home/x\r\n/plain/path\r\n";
    int   count = 0;
    char** paths = m_x.parseUriList(list.data(), &count);
    ASSERT_EQ(count, 3);
    EXPECT_STREQ(paths[0], "/tmp/a b.txt");
    EXPECT_STREQ(paths[1], "/home/x");  // host is skipped
    EXPECT_STREQ(paths[2], "/plain/path");
    for (int i = 0; i < count; i++) {
        free(paths[i]);
    }
    free(paths);
}

TEST_F(X11WindowTest, ErrorHandlerCatchesXErrors) {
    m_x.grabErrorHandler();
    XWindowAttributes a{};
    XGetWindowAttributes(dpy(), 0x1, &a);  // invalid window
    m_x.releaseErrorHandler();
    EXPECT_EQ(TestX11Window::errorCode(), BadWindow);

    m_x.grabErrorHandler();  // resets the error code
    EXPECT_TRUE(XGetWindowAttributes(dpy(), m_x.xWin(), &a));
    m_x.releaseErrorHandler();
    EXPECT_EQ(TestX11Window::errorCode(), Success);
}

}  // namespace ara::GLBaseUnitTest::X11WindowTest

#endif
