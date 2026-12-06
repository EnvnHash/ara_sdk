#include "GeometryTestCommon.h"

#include <GeoPrimitives/Circle.h>
#include <Meshes/MPCircle.h>

namespace ara::GLBaseUnitTest::CircleTest {

using namespace Geometry;
using CircleTest = GLBaseTest;

// bug: MPCircle asserts on construction (see MPCircleTest); after that the constructors read m_mesh->getFormat()
// with m_mesh == nullptr (the MPCircle is stored in m_circ instead)
TEST_F(CircleTest, DISABLED_Construct) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    Circle def;
    EXPECT_GT(def.getNrVert(), 0);
}

// bug: see DISABLED_Construct
TEST_F(CircleTest, DISABLED_RenderRing) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    Circle          circle(32, 0.5f, 0.25f, TWO_PI, kRed);
    EXPECT_EQ(circle.getNrVert(), 32 * 6);
    renderWith(shCol, [&] { circle.draw(); });
    EXPECT_EQ(pixelAtNdc(0.375f, 0.f), kRedPx);
    EXPECT_EQ(pixelAtNdc(0.f, -0.375f), kRedPx);
    EXPECT_EQ(pixelAtNdc(0.f, 0.f), kBlackPx);  // hole
    EXPECT_EQ(pixelAtNdc(0.6f, 0.f), kBlackPx);
}

}  // namespace ara::GLBaseUnitTest::CircleTest
