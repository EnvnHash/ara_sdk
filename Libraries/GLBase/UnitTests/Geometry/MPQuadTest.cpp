#include "GeometryTestCommon.h"

#include <Meshes/MPQuad.h>

namespace ara::GLBaseUnitTest::MPQuadTest {

using namespace Geometry;

// all tests are disabled. bugs: setPositions() uses &corner[3] (glm asserts on the out of range index), and init()
// appends m_positions/m_normals/m_texCoords to themselves (reading through a pointer that dangles once the vector
// reallocates), doubling the vertex count to 12

// bug: see above
TEST(MPQuadTest, DISABLED_VertexCount) {
    MPQuad q(0.f, 0.f, 2.f, 2.f);
    EXPECT_EQ(q.getNrPositions(), 6);
    EXPECT_EQ(q.getTexCoords()->size(), 12u);
}

// bug: additionally the corners are mislabeled ("upperLeft" is the upper right corner...), so the two triangles
// overlap and the left corner of the quad stays uncovered
TEST(MPQuadTest, DISABLED_CoversRectangle) {
    MPQuad     q(0.f, 0.f, 2.f, 2.f);  // x, y is the center
    const auto pos = meshVec3(q);
    ASSERT_GE(pos.size(), 6u);
    auto inTri = [](glm::vec2 p, glm::vec2 a, glm::vec2 b, glm::vec2 c) {
        auto s = [](glm::vec2 p1, glm::vec2 p2, glm::vec2 p3) {
            return (p1.x - p3.x) * (p2.y - p3.y) - (p2.x - p3.x) * (p1.y - p3.y);
        };
        const float d1 = s(p, a, b), d2 = s(p, b, c), d3 = s(p, c, a);
        return !((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0));
    };
    for (glm::vec2 p : {glm::vec2{-0.8f, 0.f}, glm::vec2{0.8f, 0.f}, glm::vec2{0.f, 0.8f}, glm::vec2{0.f, -0.8f}}) {
        bool covered = false;
        for (int t = 0; t < 2; t++) {
            covered |= inTri(p, pos[t * 3], pos[t * 3 + 1], pos[t * 3 + 2]);
        }
        EXPECT_TRUE(covered) << p.x << ", " << p.y;
    }
}

// bug: additionally setNormals() ignores inNormal and always writes (0,0,1)
TEST(MPQuadTest, DISABLED_NormalParameter) {
    MPQuad q(0.f, 0.f, 1.f, 1.f, {1.f, 0.f, 0.f});
    for (const auto& n : meshVec3(q, CoordType::Normal)) EXPECT_EQ(n, glm::vec3(1, 0, 0));
    for (const auto& p : meshVec3(q)) EXPECT_NEAR(p.x, 0.f, 1e-5f);  // rotated into the yz plane
}

}  // namespace ara::GLBaseUnitTest::MPQuadTest
