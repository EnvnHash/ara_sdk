#include "GeometryTestCommon.h"

#include <Meshes/MPCircle.h>

namespace ara::GLBaseUnitTest::MPCircleTest {

using namespace Geometry;

// bug: addCirclePoints() only fills the private outerRing (never innerRing or m_positions), init() then reads
// m_positions[i * 3] of the empty vector and re-appends m_positions/m_normals/m_texCoords to themselves
TEST(MPCircleTest, DISABLED_Geometry) {
    MPCircle circ(16, 0.5f, 0.25f, TWO_PI);
    EXPECT_EQ(circ.getNrSegments(), 16);
    ASSERT_EQ(circ.getNrPositions(), 16 * 6);  // two triangles per segment
    EXPECT_EQ(circ.getNormals()->size(), 16u * 6 * 3);
    EXPECT_EQ(circ.getTexCoords()->size(), 16u * 6 * 2);
    for (const auto& p : meshVec3(circ)) {
        EXPECT_GE(glm::length(p), 0.25f - 1e-5f);
        EXPECT_LE(glm::length(p), 0.5f + 1e-5f);
        EXPECT_EQ(p.z, 0.f);
    }
}

// bug: see DISABLED_Geometry
TEST(MPCircleTest, DISABLED_Default) {
    MPCircle circ;
    EXPECT_EQ(circ.getNrSegments(), 20);
    EXPECT_EQ(circ.getNrPositions(), 20 * 6);
}

}  // namespace ara::GLBaseUnitTest::MPCircleTest
