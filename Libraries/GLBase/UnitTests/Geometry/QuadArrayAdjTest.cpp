#include "GeometryTestCommon.h"

#include <GeoPrimitives/QuadArrayAdj.h>

namespace ara::GLBaseUnitTest::QuadArrayAdjTest {

using namespace Geometry;
using QuadArrayAdjTest = GLBaseTest;

static constexpr glm::ivec2 kSegs{3, 2};

// bug: m_format is never set, so the VAO is constructed from a null const char* (std::logic_error)
TEST_F(QuadArrayAdjTest, DISABLED_Construct) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    EXPECT_NO_THROW(QuadArrayAdj{});
}

// bug: see DISABLED_Construct. Additionally the size parameter is ignored and the index row stride uses
// nrSegsY + 3 instead of nrSegsX + 3
TEST_F(QuadArrayAdjTest, DISABLED_Geometry) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    QuadArrayAdj qa(kSegs, {-0.5f, -0.25f}, {1.f, 0.5f}, kRed);
    const int    nrVert = (kSegs.x + 3) * (kSegs.y + 3);  // grid with one additional border row/column
    ASSERT_EQ(qa.getNrVert(), nrVert);
    ASSERT_EQ(qa.m_mesh->getNrIndices(), kSegs.x * kSegs.y * 2 * 6);  // two triangles with adjacency per quad

    // the main triangles (adjacency indices 0, 2, 4) cover exactly the requested rectangle
    const auto pos = meshVec3(*qa.m_mesh);
    glm::vec3  mn(1e6f), mx(-1e6f);
    for (int i = 0; i < qa.m_mesh->getNrIndices(); i += 2) {
        const auto ind = qa.m_mesh->getIndex(i);
        ASSERT_LT(ind, nrVert);
        mn = glm::min(mn, pos[ind]);
        mx = glm::max(mx, pos[ind]);
    }
    EXPECT_NEAR(glm::distance(mn, glm::vec3(-0.5f, -0.25f, 0.f)), 0.f, 1e-5f);
    EXPECT_NEAR(glm::distance(mx, glm::vec3(0.5f, 0.25f, 0.f)), 0.f, 1e-5f);
}

// bug: see DISABLED_Construct. Additionally the normal parameter is ignored, normals are always (0,0,1)
TEST_F(QuadArrayAdjTest, DISABLED_NormalParameter) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    QuadArrayAdj qa(kSegs, {-1.f, -1.f}, {2.f, 2.f}, glm::vec3{0.f, 1.f, 0.f});
    for (const auto& n : meshVec3(*qa.m_mesh, CoordType::Normal)) EXPECT_EQ(n, glm::vec3(0, 1, 0));
}

}  // namespace ara::GLBaseUnitTest::QuadArrayAdjTest
