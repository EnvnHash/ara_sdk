#include "GLBaseUnitTestCommon.h"
#include <Utils/BoundingBoxer.h>
#include <Utils/VAO.h>

namespace ara::GLBaseUnitTest::BoundingBoxerTest {

using namespace glm;

static void expectVecNear(const vec3& a, const vec3& b, float eps = 1e-5f) {
    for (int i = 0; i < 3; i++) {
        EXPECT_NEAR(a[i], b[i], eps) << to_string(a) << " vs " << to_string(b);
    }
}

using BoundingBoxerTest = GLBaseTest;

TEST_F(BoundingBoxerTest, CalculatesBoundsOfDrawnTriangles) {
    GLBase glbase;
    ASSERT_TRUE(glbase.init(false));
    glbase.makeCurrent();

    {
        BoundingBoxer bb(&glbase);
        ASSERT_NE(bb.getShader(), nullptr);

        // two triangles, coordinates partially outside of [-1, 1]
        const std::vector<GLfloat> pos{-0.5f, -0.25f, 0.1f, 1.f,  0.75f, 0.5f, -0.3f, 1.f,  0.f, 0.9f, 0.2f, 1.f,
                                       2.f,   -3.f,   0.f,  1.f,  1.5f,  0.f, 0.f,   1.f,  1.f, -1.f, 0.5f, 1.f};
        VAO vao("position:4f", GL_STATIC_DRAW);
        vao.upload(CoordType::Position, pos.data(), 6);

        bb.begin();
        vao.draw(GL_TRIANGLES);
        bb.end();
        EXPECT_EQ(postGLError(), GL_NO_ERROR);

        expectVecNear(bb.getBoundMin(), {-0.5f, -3.f, -0.3f});
        expectVecNear(bb.getBoundMax(), {2.f, 0.9f, 0.5f});
        expectVecNear(bb.getCenter(), (bb.getBoundMin() + bb.getBoundMax()) * 0.5f);

        // the model matrix is applied before the bounds are calculated
        const mat4 model = translate(vec3{10.f, 0.f, 0.f}) * glm::scale(vec3{2.f});
        bb.begin();
        bb.sendModelMat(const_cast<GLfloat*>(value_ptr(model)));
        vao.draw(GL_TRIANGLES);
        bb.end();

        expectVecNear(bb.getBoundMin(), vec3{9.f, -6.f, -0.6f});
        expectVecNear(bb.getBoundMax(), vec3{14.f, 1.8f, 1.f});
        expectVecNear(bb.getCenter(), vec3{11.5f, -2.1f, 0.2f});
    }
    glbase.destroy();
}

}  // namespace ara::GLBaseUnitTest::BoundingBoxerTest
