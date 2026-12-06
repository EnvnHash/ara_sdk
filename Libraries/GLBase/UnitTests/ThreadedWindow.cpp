#include "GLBaseUnitTestCommon.h"

namespace ara::GLBaseUnitTest::ThreadedWindow {

TEST_F(GLBaseTest, ThreadedWindow) {
    ASSERT_TRUE(glfwInit());

    // independent windows, each with its own context and resources, drawing in parallel
    std::vector<GLFWWindow> windows(4);
    ASSERT_NO_FATAL_FAILURE(createWindows(windows));

    std::vector<Rgba> pixels(windows.size());
    runPerWindowThread(windows, [&](int i) {
        ShaderCollector shCol;
        drawRedQuad(shCol, windows[i].getSize());
        pixels[i] = readPixel({0, 0});
        windows[i].swap();
    });

    for (const auto& px : pixels) {
        EXPECT_EQ(px, kRedPx);
    }
    destroyWindows(windows);
}

}
