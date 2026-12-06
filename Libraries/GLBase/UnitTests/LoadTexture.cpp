#include "GLBaseUnitTestCommon.h"

namespace ara::GLBaseUnitTest::LoadTexture {

// loadTexTest.png consists of a 4x4 grid of colored cells (rows bottom to top, as read back by OpenGL)
constexpr std::array<std::array<Rgba, 4>, 4> kPattern{{
    {kRedPx, kGreenPx, kBluePx, kCyanPx},
    {kBluePx, kCyanPx, kMagentaPx, kYellowPx},
    {kMagentaPx, kYellowPx, kRedPx, kGreenPx},
    {kRedPx, kGreenPx, kBluePx, kCyanPx},
}};

/// loads loadTexTest.png with the given number of mipmap levels, draws it to the full viewport and checks the
/// center of each grid cell
static void drawAndCheckTexture(const glm::ivec2& size, int nrMipMaps) {
    GLBase          glbase;
    ShaderCollector shCol;
    Texture         tex(&glbase);
    ASSERT_NE(tex.loadTexture2D(testData("loadTexTest.png").string(), nrMipMaps), 0U);
    ASSERT_EQ(postGLError(), GL_NO_ERROR);

    const auto quad = makeQuad();
    beginFrame(size);
    drawTexQuad(*quad, shCol.getStdTex(), tex.getId());

    const auto data     = readPixels(size);
    const int  cellSize = size.x / 4;
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            const glm::ivec2 pos{x * cellSize + cellSize / 2, y * cellSize + cellSize / 2};
            EXPECT_EQ(pixelAt(data, size.x, pos), kPattern[y][x]) << "cell " << x << ", " << y;
        }
    }
}

TEST_F(GLBaseTest, LoadTexture) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    drawAndCheckTexture(winSize(), 1);
}

TEST_F(GLBaseTest, LoadTextureMipMap) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    drawAndCheckTexture(winSize(), 8);
}

}
