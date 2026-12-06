#include "GeometryTestCommon.h"

#include <GeoPrimitives/Line.h>

namespace ara::GLBaseUnitTest::LineTest {

using namespace Geometry;
using LineTest = GLBaseTest;

TEST_F(LineTest, Geometry) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    EXPECT_EQ(Line().getNrVert(), 100);

    Line line(5, kRed);
    EXPECT_EQ(line.m_nrSegments, 5);
    EXPECT_EQ(line.m_color, kRed);
    ASSERT_EQ(line.getNrVert(), 5);  // m_nrSegments is the number of points

    // evenly distributed along the x-axis from -1 to 1, in the mesh and on the GPU
    const auto gpu = readAttrib<3>(*line.m_vao, CoordType::Position, 5);
    EXPECT_EQ(meshVec3(*line.m_mesh), gpu);
    for (int i = 0; i < 5; i++) {
        EXPECT_EQ(gpu[i], glm::vec3(-1.f + 0.5f * static_cast<float>(i), 0.f, 0.f));
    }
}

TEST_F(LineTest, Render) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    Line            line(10, kRed);
    // shift by half a pixel, so that the line runs through the center of pixel row 32
    const float halfPix = 1.f / static_cast<float>(kWinSize.y);
    renderWith(shCol, [&] { line.draw(GL_LINE_STRIP); }, glm::translate(glm::vec3(0.f, halfPix, 0.f)));
    for (int x : {2, 20, 40, 60}) {
        EXPECT_EQ(readPixel({x, 32}), kRedPx) << x;
        EXPECT_EQ(readPixel({x, 30}), kBlackPx) << x;
        EXPECT_EQ(readPixel({x, 34}), kBlackPx) << x;
    }
}

}  // namespace ara::GLBaseUnitTest::LineTest
