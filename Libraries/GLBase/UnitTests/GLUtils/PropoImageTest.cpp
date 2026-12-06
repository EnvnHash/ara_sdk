#include "GLBaseUnitTestCommon.h"
#include <Utils/PropoImage.h>

namespace ara::GLBaseUnitTest::PropoImageTest {

using PropoImageTest = GLBaseTest;

constexpr glm::ivec2 kWinSize{64, 32};

/// renders the image with the standard texture shader onto a black background
std::vector<GLubyte> render(const PropoImage& img, ShaderCollector& shCol) {
    glClearColor(0.f, 0.f, 0.f, 1.f);
    beginFrame(kWinSize);
    auto sh = shCol.getStdTex();
    sh->begin();
    sh->setIdentMatrix4fv("m_pvm");
    sh->setUniform1i("tex", 0);
    img.draw();
    return readPixels(kWinSize);
}

bool isBlack(const Rgba& px) { return px == kBlackPx; }

TEST_F(PropoImageTest, KeepsAspectRatio) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    GLBase glbase;
    // 64x64 image, half the screen width on a 2:1 screen -> covers half the screen height too
    PropoImage img(&glbase, testData("loadTexTest.png").string(), kWinSize.x, kWinSize.y, 0.5f);
    EXPECT_NE(img.getTexId(), 0);
    EXPECT_FLOAT_EQ(img.getImgAspectRatio(), 1.f);
    EXPECT_FLOAT_EQ(img.getImgHeight(), 1.f);

    img.setWidth(0.25f);
    EXPECT_FLOAT_EQ(img.getImgHeight(), 0.5f);
}

TEST_F(PropoImageTest, CenterAndUpperRightPlacement) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    GLBase          glbase;
    ShaderCollector shCol;

    // CENTER: x in [-0.25, 0.25] -> pixels [24, 40), y in [-0.5, 0.5] -> pixels [8, 24)
    PropoImage center(&glbase, testData("loadTexTest.png").string(), kWinSize.x, kWinSize.y, 0.5f);
    auto       data = render(center, shCol);
    EXPECT_EQ(pixelAt(data, kWinSize.x, {26, 10}), kRedPx);  // lower left cell of the image is red
    EXPECT_TRUE(isBlack(pixelAt(data, kWinSize.x, {20, 16})));
    EXPECT_TRUE(isBlack(pixelAt(data, kWinSize.x, {44, 16})));
    EXPECT_TRUE(isBlack(pixelAt(data, kWinSize.x, {32, 4})));

    // UPPER_RIGHT: x in [0.5, 1] -> pixels [48, 64), y in [0, 1] -> pixels [16, 32)
    PropoImage upperRight(&glbase, testData("loadTexTest.png").string(), kWinSize.x, kWinSize.y, 0.5f,
                          PropoImage::UPPER_RIGHT);
    data = render(upperRight, shCol);
    EXPECT_EQ(pixelAt(data, kWinSize.x, {50, 18}), kRedPx);
    EXPECT_TRUE(isBlack(pixelAt(data, kWinSize.x, {44, 24})));
    EXPECT_TRUE(isBlack(pixelAt(data, kWinSize.x, {56, 12})));
}

// BUG: UPPER_LEFT, LOWER_LEFT and LOWER_RIGHT use 1 - border instead of -1 + border for the left / bottom edge,
// placing the image (partly) outside the screen
TEST_F(PropoImageTest, DISABLED_CornerPlacements) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    GLBase          glbase;
    ShaderCollector shCol;
    // lower left texel of the image (red) for each placement
    const std::vector<std::pair<PropoImage::propoImagePos, glm::ivec2>> cases{
        {PropoImage::UPPER_LEFT, {2, 18}}, {PropoImage::LOWER_LEFT, {2, 2}}, {PropoImage::LOWER_RIGHT, {50, 2}}};
    for (const auto& [pos, px] : cases) {
        PropoImage img(&glbase, testData("loadTexTest.png").string(), kWinSize.x, kWinSize.y, 0.5f, pos);
        EXPECT_EQ(pixelAt(render(img, shCol), kWinSize.x, px), kRedPx) << pos;
    }
}

// BUG: setWidth() scales the Quad via GeoPrimitive::scale(), which does nothing since Quad doesn't keep a mesh,
// so the drawn image keeps its old size
TEST_F(PropoImageTest, DISABLED_SetWidthResizesDrawnImage) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    GLBase          glbase;
    ShaderCollector shCol;
    PropoImage      img(&glbase, testData("loadTexTest.png").string(), kWinSize.x, kWinSize.y, 0.5f);
    img.setWidth(0.25f);  // now x in [-0.125, 0.125] -> pixels [28, 36)
    EXPECT_TRUE(isBlack(pixelAt(render(img, shCol), kWinSize.x, {25, 16})));
}

}  // namespace ara::GLBaseUnitTest::PropoImageTest
