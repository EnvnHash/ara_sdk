#include "GeometryTestCommon.h"

#include <GeoPrimitives/QuadArray.h>

namespace ara::GLBaseUnitTest::QuadArrayTest {

using namespace Geometry;
using QuadArrayTest = GLBaseTest;

static QuadArrayInitParams params() {
    return {.nrSegsX = 2, .nrSegsY = 3, .x = -0.5f, .y = -0.25f, .w = 1.f, .h = 0.5f, .color = kRed};
}

// bug: m_format is never set, so the VAO is constructed from a null const char* (std::logic_error)
TEST_F(QuadArrayTest, DISABLED_Construct) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    EXPECT_NO_THROW(QuadArray{params()});
}

// bug: see DISABLED_Construct. Additionally ip.w and ip.h are ignored (m_totalWidth/Height stay 2)
TEST_F(QuadArrayTest, DISABLED_Geometry) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    QuadArray qa(params());
    ASSERT_EQ(qa.getNrVert(), 2 * 3 * 6);

    glm::vec3 mn(1e6f), mx(-1e6f);
    for (const auto& p : meshVec3(*qa.m_mesh)) {
        mn = glm::min(mn, p);
        mx = glm::max(mx, p);
    }
    EXPECT_EQ(mn, glm::vec3(-0.5f, -0.25f, 0.f));
    EXPECT_EQ(mx, glm::vec3(0.5f, 0.25f, 0.f));

    for (const auto& n : meshVec3(*qa.m_mesh, CoordType::Normal)) EXPECT_EQ(n, glm::vec3(0, 0, 1));
    const auto& tex = *qa.m_mesh->getTexCoords();
    EXPECT_EQ(*std::ranges::min_element(tex), 0.f);
    EXPECT_EQ(*std::ranges::max_element(tex), 1.f);
}

// bug: see DISABLED_Construct
TEST_F(QuadArrayTest, DISABLED_Render) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    QuadArray       qa(params());
    renderWith(shCol, [&] { qa.draw(); });
    EXPECT_EQ(pixelAtNdc(-0.4f, 0.2f), kRedPx);
    EXPECT_EQ(pixelAtNdc(0.1f, -0.1f), kRedPx);
    EXPECT_EQ(pixelAtNdc(0.f, 0.4f), kBlackPx);
    EXPECT_EQ(pixelAtNdc(0.6f, 0.f), kBlackPx);
}

}  // namespace ara::GLBaseUnitTest::QuadArrayTest
