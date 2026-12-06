#include "GeometryTestCommon.h"

#include <GeoPrimitives/Cube_TexMap.h>

namespace ara::GLBaseUnitTest::Cube_TexMapTest {

using namespace Geometry;
using Cube_TexMapTest = GLBaseTest;

TEST_F(Cube_TexMapTest, Geometry) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    Cube_TexMap cube(0.5f, 0.25f, 0.75f);
    ASSERT_EQ(cube.getNrVert(), 36);

    const auto pos = readAttrib<4>(*cube.m_vao, CoordType::Position, 36);
    const auto nor = readAttrib<3>(*cube.m_vao, CoordType::Normal, 36);
    const auto tex = readAttrib<2>(*cube.m_vao, CoordType::TexCoord, 36);

    std::set<std::array<float, 3>> faceNormals;
    for (int i = 0; i < 36; i++) {
        EXPECT_EQ(glm::abs(glm::vec3(pos[i])), glm::vec3(0.5f, 0.25f, 0.75f)) << i;
        EXPECT_TRUE(glm::all(glm::greaterThanEqual(tex[i], glm::vec2(0.f)) && glm::lessThanEqual(tex[i], glm::vec2(1.f))));
        faceNormals.insert({nor[i].x, nor[i].y, nor[i].z});
    }
    EXPECT_EQ(faceNormals.size(), 6u);

    // each triangle is counter-clockwise seen from outside, its vertices lie on the face its normal points to
    for (int t = 0; t < 12; t++) {
        const glm::vec3 a(pos[t * 3]), b(pos[t * 3 + 1]), c(pos[t * 3 + 2]);
        const auto      n = nor[t * 3];
        EXPECT_GT(glm::dot(glm::cross(b - a, c - a), n), 0.f) << "triangle " << t;
        for (int k = 0; k < 3; k++) {
            EXPECT_GT(glm::dot(glm::vec3(pos[t * 3 + k]), n), 0.f) << "triangle " << t;
        }
    }
}

TEST_F(Cube_TexMapTest, Render) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    Cube_TexMap     cube(0.5f, 0.5f, 0.5f);
    renderWith(shCol, [&] { cube.draw(); });
    EXPECT_EQ(pixelAtNdc(0.f, 0.f), kRedPx);
    EXPECT_EQ(pixelAtNdc(-0.4f, 0.4f), kRedPx);
    EXPECT_EQ(pixelAtNdc(0.6f, 0.f), kBlackPx);
    EXPECT_EQ(pixelAtNdc(0.f, -0.6f), kBlackPx);
}

}  // namespace ara::GLBaseUnitTest::Cube_TexMapTest
