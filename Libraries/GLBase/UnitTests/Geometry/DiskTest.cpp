#include "GeometryTestCommon.h"

#include <GeoPrimitives/Disk.h>

namespace ara::GLBaseUnitTest::DiskTest {

using namespace Geometry;
using DiskTest = GLBaseTest;

static constexpr int kSubDiv = 32;

TEST_F(DiskTest, Geometry) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    Disk disk({1.f, 1.f}, kSubDiv);
    ASSERT_EQ(disk.getNrVert(), kSubDiv + 2);  // center + closed rim

    const auto pos = readAttrib<3>(*disk.m_vao, CoordType::Position, kSubDiv + 2);
    const auto nor = readAttrib<3>(*disk.m_vao, CoordType::Normal, kSubDiv + 2);
    const auto tex = readAttrib<2>(*disk.m_vao, CoordType::TexCoord, kSubDiv + 2);
    EXPECT_EQ(pos[0], glm::vec3(0.f));
    EXPECT_EQ(tex[0], glm::vec2(0.5f));
    EXPECT_NEAR(glm::distance(pos[1], pos.back()), 0.f, 1e-5f);  // rim is closed
    for (int i = 0; i < kSubDiv + 2; i++) {
        EXPECT_EQ(nor[i], glm::vec3(0, 0, 1));
        if (i > 0) {
            EXPECT_NEAR(glm::length(pos[i]), 0.5f, 1e-5f);
            EXPECT_EQ(pos[i].z, 0.f);
            // planar mapping of the unit disk onto (0|1)
            EXPECT_NEAR(glm::distance(tex[i], glm::vec2(pos[i]) + 0.5f), 0.f, 1e-5f);
        }
    }
}

TEST_F(DiskTest, RenderAsTriangleFan) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    Disk            disk({1.f, 1.f}, kSubDiv);
    renderWith(shCol, [&] { disk.draw(GL_TRIANGLE_FAN); });
    EXPECT_EQ(pixelAtNdc(0.f, 0.f), kWhitePx);
    EXPECT_EQ(pixelAtNdc(-0.45f, 0.f), kWhitePx);
    EXPECT_EQ(pixelAtNdc(0.3f, 0.3f), kWhitePx);
    EXPECT_EQ(pixelAtNdc(0.f, 0.6f), kBlackPx);
    EXPECT_EQ(pixelAtNdc(0.4f, 0.4f), kBlackPx);  // outside the circle, inside its bounding box
}

// bug: Disk doesn't override draw(), so the triangle fan is drawn as GL_TRIANGLES
TEST_F(DiskTest, DISABLED_DefaultDrawIsFilled) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    Disk            disk({1.f, 1.f}, kSubDiv);
    renderWith(shCol, [&] { disk.draw(); });
    EXPECT_EQ(pixelAtNdc(-0.3f, 0.f), kWhitePx);
    EXPECT_EQ(pixelAtNdc(0.f, -0.3f), kWhitePx);
}

// bug: the height (size.y) is ignored, the rim always uses size.x
TEST_F(DiskTest, DISABLED_EllipseFromSize) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    Disk       disk({1.f, 0.5f}, 4);
    const auto pos = readAttrib<3>(*disk.m_vao, CoordType::Position, 6);
    EXPECT_NEAR(pos[2].y, 0.25f, 1e-5f);  // 90 degrees
    EXPECT_NEAR(pos[1].x, 0.5f, 1e-5f);   // 0 degrees
}

// bug: the color parameter is ignored, the color buffer is always white
TEST_F(DiskTest, DISABLED_ColorParameter) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    Disk            disk({1.f, 1.f}, kSubDiv, nullptr, 1, kRed);
    renderWith(shCol, [&] { disk.draw(GL_TRIANGLE_FAN); });
    EXPECT_EQ(pixelAtNdc(0.f, 0.f), kRedPx);
}

}  // namespace ara::GLBaseUnitTest::DiskTest
