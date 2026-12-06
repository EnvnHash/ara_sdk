#include "GLBaseUnitTestCommon.h"
#include <WindowManagement/GLWindowCommon.h>

// glWinPar defaults and how its flags end up in a real (glfw) window

namespace ara::GLBaseUnitTest::GLWindowCommonTest {

using GLWindowCommonTest = GLBaseTest;

TEST_F(GLWindowCommonTest, GlWinParDefaults) {
    const glWinPar gp;
    EXPECT_TRUE(gp.doInit);
    EXPECT_FALSE(gp.fullScreen);
    EXPECT_FALSE(gp.decorated);
    EXPECT_FALSE(gp.createHidden);
    EXPECT_TRUE(gp.resizeable);
    EXPECT_TRUE(gp.hidInput);
    EXPECT_FALSE(gp.hidExtern);
    EXPECT_EQ(gp.nrSamples, 2u);
    EXPECT_EQ(gp.size, glm::ivec2(1, 1));
    EXPECT_EQ(gp.shift, glm::ivec2(0, 0));
    EXPECT_EQ(gp.shareCont, nullptr);
    EXPECT_EQ(gp.contScale, glm::vec2(1.f));
    EXPECT_EQ(gp.title, "GLBase");
}

TEST_F(GLWindowCommonTest, FlagsAreAppliedToGlfwWindow) {
    struct Case {
        std::string name;
        glWinPar    gp;
        int         attrib;
        int         expected;
    };
    const std::vector<Case> cases{
        {"decorated", {.decorated = true}, GLFW_DECORATED, GLFW_TRUE},
        {"undecorated", {.decorated = false}, GLFW_DECORATED, GLFW_FALSE},
        {"resizeable", {.resizeable = true}, GLFW_RESIZABLE, GLFW_TRUE},
        {"notResizeable", {.resizeable = false}, GLFW_RESIZABLE, GLFW_FALSE},
        {"hidden", {.createHidden = true}, GLFW_VISIBLE, GLFW_FALSE},
        {"visible", {.createHidden = false}, GLFW_VISIBLE, GLFW_TRUE},
        {"floating", {.floating = true}, GLFW_FLOATING, GLFW_TRUE},
        {"notFloating", {.floating = false}, GLFW_FLOATING, GLFW_FALSE},
    };

    for (const auto& c : cases) {
        auto gp  = c.gp;
        gp.shift = {100, 100};
        gp.size  = {120, 80};
        GLFWWindow win;
        ASSERT_TRUE(win.create(gp)) << c.name;
        EXPECT_EQ(glfwGetWindowAttrib(win.getCtx(), c.attrib), c.expected) << c.name;
        win.destroy();
    }
}

TEST_F(GLWindowCommonTest, NrSamplesSetsDefaultFramebufferSamples) {
    for (const unsigned samples : {0u, 4u}) {
        GLFWWindow win;
        ASSERT_TRUE(win.create(glWinPar{.nrSamples = samples, .size = {64, 64}}));
        ASSERT_TRUE(initGLEW());
        GLint s = -1;
        glGetIntegerv(GL_SAMPLES, &s);
        EXPECT_EQ(s, static_cast<GLint>(samples));
        win.destroy();
    }
}

}  // namespace ara::GLBaseUnitTest::GLWindowCommonTest
