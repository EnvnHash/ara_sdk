#include "GeometryTestCommon.h"

#include <GeoPrimitives/Cube.h>

namespace ara::GLBaseUnitTest::CubeTest {

using namespace Geometry;
using CubeTest = GLBaseTest;

TEST_F(CubeTest, Geometry) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    Cube cube(0.5f, 0.25f, 0.75f);
    ASSERT_EQ(cube.getNrVert(), 8);
    EXPECT_EQ(cube.m_vao->getNrIndices(), 17u);

    // the dimensions are half extents: corners at (+-w, +-h, +-d)
    const auto pos = readAttrib<4>(*cube.m_vao, CoordType::Position, 8);
    const auto nor = readAttrib<4>(*cube.m_vao, CoordType::Normal, 8);
    for (int i = 0; i < 8; i++) {
        EXPECT_EQ(glm::abs(glm::vec3(pos[i])), glm::vec3(0.5f, 0.25f, 0.75f)) << i;
        EXPECT_EQ(pos[i].w, 1.f);
        // corner normals point outwards along the diagonal
        EXPECT_NEAR(glm::length(glm::vec3(nor[i])), 1.f, 1e-5f);
        EXPECT_EQ(glm::sign(glm::vec3(nor[i])), glm::sign(glm::vec3(pos[i])));
    }

    const auto ind = readIndices(*cube.m_vao);
    EXPECT_EQ(ind[8], 0xFFFFu);  // restart index between the two strips
    for (size_t i = 0; i < ind.size(); i++) {
        if (i != 8) EXPECT_LT(ind[i], 8u);
    }
}

TEST_F(CubeTest, Render) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    Cube            cube(0.5f, 0.5f, 0.5f);
    renderWith(shCol, [&] { cube.draw(); });
    EXPECT_EQ(pixelAtNdc(0.f, 0.f), kWhitePx);  // vertex colors are white
    EXPECT_EQ(pixelAtNdc(0.4f, -0.4f), kWhitePx);
    EXPECT_EQ(pixelAtNdc(0.6f, 0.f), kBlackPx);
    EXPECT_EQ(pixelAtNdc(-0.8f, 0.8f), kBlackPx);
}

}  // namespace ara::GLBaseUnitTest::CubeTest
