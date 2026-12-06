#include "GLBaseUnitTestCommon.h"

namespace ara::GLBaseUnitTest::DrawQuad {

TEST_F(GLBaseTest, DrawQuad) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{1920, 1080}));

    ShaderCollector shCol;
    drawRedQuad(shCol, winSize());
    EXPECT_EQ(readPixel({0, 0}), kRedPx);
    m_win.swap();
}

}
