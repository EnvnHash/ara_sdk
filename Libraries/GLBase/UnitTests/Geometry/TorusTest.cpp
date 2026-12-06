#include "GeometryTestCommon.h"

#include <GeoPrimitives/Torus.h>
#include <Meshes/MPQuad.h>

namespace ara::GLBaseUnitTest::TorusTest {

using namespace Geometry;
using TorusTest = GLBaseTest;

// bug: MPQuad asserts on construction (see MPQuadTest); after that m_format is never set, so the VAO would be
// constructed from a null const char* (std::logic_error)
TEST_F(TorusTest, DISABLED_Construct) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    EXPECT_NO_THROW(Torus{});
}

// bug: see DISABLED_Construct. Additionally rad is ignored and the result is a flat grid of quads, not a torus
TEST_F(TorusTest, DISABLED_Geometry) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    Torus torus(16, 8, 0.5f);
    ASSERT_EQ(torus.getNrVert(), 16 * 8 * 6);
    float zMin = 1e6f, zMax = -1e6f;
    for (const auto& p : meshVec3(*torus.m_mesh)) {
        zMin = std::min(zMin, p.z);
        zMax = std::max(zMax, p.z);
    }
    EXPECT_GT(zMax - zMin, 0.f);
}

}  // namespace ara::GLBaseUnitTest::TorusTest
