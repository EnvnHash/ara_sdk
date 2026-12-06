#include "GLBaseUnitTestCommon.h"

namespace ara::GLBaseUnitTest::ContextSharing {

TEST_F(GLBaseTest, ContextSharing) {
    GLBase glbase;
    ASSERT_TRUE(glbase.init(false));
    if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) {
        GTEST_SKIP() << "Context sharing test is unsupported on Wayland";
    }

    // windows sharing the GLBase context, all using its shader collector
    std::vector<GLFWWindow> windows(4);
    ASSERT_NO_FATAL_FAILURE(createWindows(windows, &glbase));

    std::vector<Rgba> pixels(windows.size());
    runPerWindowThread(windows, [&](int i) {
        EXPECT_TRUE(initGLEW());

        // shared resources are used, so lock the GLBase
        std::unique_lock lock(*glbase.glMtx());

        // VAOs can't be shared (they only hold state), so the quad is created per context
        drawRedQuad(glbase.shaderCollector(), windows[i].getSize());
        pixels[i] = readPixel(windows[i].getSize() / 2);
        windows[i].swap();
    });

    for (const auto& px : pixels) {
        EXPECT_EQ(px, kRedPx);
    }
    destroyWindows(windows);
}

}
