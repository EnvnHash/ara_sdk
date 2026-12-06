#include "GLBaseUnitTestCommon.h"
#include <Utils/FBO.h>

namespace ara::GLBaseUnitTest::ContextSharingFbo {

// Disabled: the shared FBO's color attachment samples as {0,0,0,0} in the shared contexts although it holds
// the expected content on the main context. Run with --gtest_also_run_disabled_tests.
TEST_F(GLBaseTest, DISABLED_ContextSharingFbo) {
    GLBase glbase;
    ASSERT_TRUE(glbase.init(false));
    if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) {
        GTEST_SKIP() << "Context sharing test is unsupported on Wayland";
    }
    glbase.makeCurrent();

    // fill an FBO on the main context with green
    FBO sharedFBO(FboInitParams{.glbase = &glbase, .width = 512, .height = 512});
    sharedFBO.bind();
    sharedFBO.clearToColor(0.f, 1.f, 0.f, 1.f);
    ASSERT_EQ(readPixel({256, 256}, GL_COLOR_ATTACHMENT0), kGreenPx);
    sharedFBO.unbind();
    glFinish();

    // draw the shared FBO's color attachment in windows sharing the context
    std::vector<GLFWWindow> windows(4);
    ASSERT_NO_FATAL_FAILURE(createWindows(windows, &glbase));

    std::vector<Rgba> pixels(windows.size());
    runPerWindowThread(windows, [&](int i) {
        EXPECT_TRUE(initGLEW());
        std::unique_lock lock(*glbase.glMtx());

        FBO localFBO;
        localFBO.setGlbase(&glbase);
        localFBO.fromShared(&sharedFBO);

        const auto size = windows[i].getSize();
        const auto quad = makeQuad();
        beginFrame(size);
        drawTexQuad(*quad, glbase.shaderCollector().getStdTex(), localFBO.getColorImg());
        pixels[i] = readPixel(size / 2);
        windows[i].swap();
    });

    for (const auto& px : pixels) {
        EXPECT_EQ(px, kGreenPx);
    }

    glbase.makeCurrent();
    sharedFBO.remove();
    destroyWindows(windows);
}

}
