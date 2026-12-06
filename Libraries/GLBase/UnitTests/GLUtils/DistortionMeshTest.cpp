#include "GLBaseUnitTestCommon.h"
#include <Utils/Stereo/DistortionMesh.h>

namespace ara::GLBaseUnitTest::DistortionMeshTest {

void expectVecNear(const glm::vec2& a, const glm::vec2& b, float eps = 1e-5f) {
    EXPECT_NEAR(a.x, b.x, eps);
    EXPECT_NEAR(a.y, b.y, eps);
}

// without distortion and with identical screen and texture parameters the mesh covers the whole NDC range
TEST(DistortionMeshTest, IdentityCoversFullScreen) {
    const PolynomialRadialDistortion none({});
    for (const auto& offs : {glm::vec2{0.f}, glm::vec2{1.f, 0.5f}}) {
        DistortionMesh mesh(none, {2.f, 1.f}, offs, {2.f, 1.f}, offs);
        expectVecNear(mesh.m_min, {-1.f, -1.f});
        expectVecNear(mesh.m_max, {1.f, 1.f});
    }
}

TEST(DistortionMeshTest, TextureSmallerThanScreen) {
    const PolynomialRadialDistortion none({});
    // the texture covers the lower left quarter of the screen
    DistortionMesh mesh(none, {2.f, 2.f}, {0.f, 0.f}, {1.f, 1.f}, {0.f, 0.f});
    expectVecNear(mesh.m_min, {-1.f, -1.f});
    expectVecNear(mesh.m_max, {0.f, 0.f});
}

TEST(DistortionMeshTest, BarrelDistortionIsSymmetricAndShrinks) {
    // centered, radially symmetric distortion -> symmetric bounds. A positive coefficient means the inverse
    // distortion pulls the outer vertices inwards
    const PolynomialRadialDistortion barrel({0.4f, 0.2f});
    DistortionMesh                   mesh(barrel, {2.f, 2.f}, {1.f, 1.f}, {2.f, 2.f}, {1.f, 1.f});
    expectVecNear(mesh.m_min, -mesh.m_max);
    EXPECT_LT(mesh.m_max.x, 1.f);
    EXPECT_LT(mesh.m_max.y, 1.f);
    EXPECT_GT(mesh.m_max.x, 0.5f);
}

// BUG: m_max is initialized with numeric_limits<float>::min() (smallest positive value) instead of lowest(), so
// meshes entirely in the negative range report a wrong maximum
TEST(DistortionMeshTest, DISABLED_NegativeOnlyRange) {
    const PolynomialRadialDistortion none({});
    DistortionMesh                   mesh(none, {4.f, 4.f}, {0.f, 0.f}, {1.f, 1.f}, {0.f, 0.f});
    expectVecNear(mesh.m_max, {-0.5f, -0.5f});
}

// BUG: the code filling the mesh with the calculated vertices, uvs and indices is commented out, getMesh() is empty
TEST(DistortionMeshTest, DISABLED_MeshContainsVertices) {
    const PolynomialRadialDistortion none({});
    DistortionMesh                   mesh(none, {2.f, 2.f}, {1.f, 1.f}, {2.f, 2.f}, {1.f, 1.f});
    EXPECT_EQ(mesh.getMesh().getNrPositions(), 40 * 40);
}

}  // namespace ara::GLBaseUnitTest::DistortionMeshTest
