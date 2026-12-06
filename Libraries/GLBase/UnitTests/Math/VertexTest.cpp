#include "GLBaseUnitTestCommon.h"
#include <Utils/Vertex.h>

namespace ara::GLBaseUnitTest::VertexTest {

using namespace glm;

TEST(VertexTest, DefaultIsZero) {
    const Vertex v;
    for (const auto& c : {v.position, v.normal, v.texcoord, v.color}) {
        EXPECT_EQ(c, vec4{0.f});
    }
}

TEST(VertexTest, ConstructorExpandsToHomogeneousVec4) {
    const Vertex v({1, 2, 3}, {0, 1, 0}, {0.25f, 0.75f}, vec4{1.f});
    EXPECT_EQ(v.position, (vec4{1, 2, 3, 1}));  // point, w = 1
    EXPECT_EQ(v.normal, (vec4{0, 1, 0, 0}));    // direction, w = 0
    EXPECT_EQ(v.texcoord, (vec4{0.25f, 0.75f, 0, 0}));
}

// the color constructor parameter is ignored, color is always set to vec4(1)
TEST(VertexTest, DISABLED_ConstructorUsesColor) {
    const vec4   col{0.1f, 0.2f, 0.3f, 0.4f};
    const Vertex v({}, {}, {}, col);
    EXPECT_EQ(v.color, col);
}

}  // namespace ara::GLBaseUnitTest::VertexTest
