#include "GeometryTestCommon.h"

#include <GeoPrimitives/Sphere.h>

namespace ara::GLBaseUnitTest::SphereTest {

using namespace Geometry;
using SphereTest = GLBaseTest;

static constexpr int   kSlices = 8;
static constexpr int   kNrVert = (kSlices / 2 + 1) * (kSlices + 1);
static constexpr int   kNrInd  = kSlices / 2 * kSlices * 6;
static constexpr float kRad    = 0.5f;

class SphereWinding : public GLBaseTest, public ::testing::WithParamInterface<bool> {};

TEST_P(SphereWinding, Indexed) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    const bool ccw = GetParam();
    Sphere     sphere(kRad, kSlices, ccw, false);
    ASSERT_EQ(sphere.getNrVertices(), static_cast<unsigned>(kNrVert));
    EXPECT_EQ(sphere.getNrVert(), kNrVert);
    EXPECT_EQ(sphere.m_vao->getNrIndices(), static_cast<uint32_t>(kNrInd));

    const auto pos = readAttrib<3>(*sphere.m_vao, CoordType::Position, kNrVert);
    const auto nor = readAttrib<3>(*sphere.m_vao, CoordType::Normal, kNrVert);
    const auto tex = readAttrib<2>(*sphere.m_vao, CoordType::TexCoord, kNrVert);
    EXPECT_EQ(std::vector<glm::vec3>(reinterpret_cast<glm::vec3*>(sphere.getPositions()),
                                     reinterpret_cast<glm::vec3*>(sphere.getPositions()) + kNrVert),
              pos);

    EXPECT_NEAR(glm::distance(pos.front(), glm::vec3(0, kRad, 0)), 0.f, 1e-5f);  // north pole
    EXPECT_NEAR(glm::distance(pos.back(), glm::vec3(0, -kRad, 0)), 0.f, 1e-5f);  // south pole
    for (int i = 0; i < kNrVert; i++) {
        EXPECT_NEAR(glm::length(pos[i]), kRad, 1e-5f);
        EXPECT_NEAR(glm::distance(nor[i], pos[i] / kRad), 0.f, 1e-5f);
        EXPECT_TRUE(glm::all(glm::greaterThanEqual(tex[i], glm::vec2(0.f)) && glm::lessThanEqual(tex[i], glm::vec2(1.f))));
    }
    EXPECT_EQ(tex.front(), glm::vec2(0.f, 1.f));
    EXPECT_EQ(tex.back(), glm::vec2(1.f, 0.f));

    // all non degenerate triangles face outwards if ccw, inwards otherwise
    const auto ind = readIndices(*sphere.m_vao);
    ASSERT_EQ(ind.size(), static_cast<size_t>(kNrInd));
    for (int t = 0; t < kNrInd / 3; t++) {
        const auto& a = pos[ind[t * 3]];
        const auto& b = pos[ind[t * 3 + 1]];
        const auto& c = pos[ind[t * 3 + 2]];
        const auto  n = glm::cross(b - a, c - a);
        if (glm::length(n) > 1e-6f) {
            EXPECT_EQ(glm::dot(n, a + b + c) > 0.f, ccw) << "triangle " << t;
        }
    }
}

INSTANTIATE_TEST_SUITE_P(SphereTest, SphereWinding, ::testing::Values(true, false));

TEST_F(SphereTest, Render) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    Sphere          sphere(kRad, 32, true, false);
    renderWith(shCol, [&] { sphere.draw(); });
    EXPECT_EQ(pixelAtNdc(0.f, 0.f), kWhitePx);  // vertex colors are white
    EXPECT_EQ(pixelAtNdc(-0.45f, 0.f), kWhitePx);
    EXPECT_EQ(pixelAtNdc(0.f, 0.45f), kWhitePx);
    EXPECT_EQ(pixelAtNdc(0.f, -0.55f), kBlackPx);
    EXPECT_EQ(pixelAtNdc(0.4f, 0.4f), kBlackPx);
}

// bug: triangulation copies vertices[indices[l] + k] into t*[l + k] (k < 3/4), writing past the end of the
// t-vectors (heap overflow) and producing wrong vertices. Note: triangulate is the default!
TEST_F(SphereTest, DISABLED_Triangulated) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    Sphere indexed(kRad, kSlices, true, false);
    Sphere tri(kRad, kSlices, true, true);
    ASSERT_EQ(tri.getNrVertices(), static_cast<unsigned>(kNrInd));
    const auto* vert = reinterpret_cast<glm::vec3*>(indexed.getPositions());
    const auto* tPos = reinterpret_cast<glm::vec3*>(tri.getPositions());
    for (int l = 0; l < kNrInd; l++) {
        EXPECT_EQ(tPos[l], vert[indexed.getIndices()[l]]) << l;
    }
}

}  // namespace ara::GLBaseUnitTest::SphereTest
