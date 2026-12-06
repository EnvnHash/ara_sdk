#ifndef __APPLE__
#include "PolygonTestCommon.h"

namespace ara::GLBaseUnitTest::PolygonTest {

TEST_F(GLBaseTest, PolygonTest) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{1024, 768}));

    ShaderCollector shCol;
    Polygon poly(&shCol);
    poly.setColor(kRed);

    // a triangle with a small triangular hole in the middle
    poly.addPoint(0, -0.7f, -0.7f);
    poly.addPoint(0, 0.7f, -0.8f);
    poly.addPoint(0, 0.f, 0.7f);

    poly.addHole();
    poly.addPoint(1, -0.1f, -0.1f);
    poly.addPoint(1, 0.1f, -0.1f);
    poly.addPoint(1, 0.f, 0.1f);

    poly.tesselate();
    EXPECT_EQ(postGLError(), GL_NO_ERROR);

    glClearColor(0.f, 0.f, 0.f, 1.f);
    beginFrame(winSize());
    auto shader = shCol.getStdCol();
    shader->begin();
    shader->setIdentMatrix4fv("m_pvm");
    poly.draw();
    poly.drawOutline();
    EXPECT_EQ(postGLError(), GL_NO_ERROR);

    const auto toPx = [&](float nx, float ny) { return glm::ivec2(glm::vec2(winSize()) * glm::vec2(nx, ny)); };
    EXPECT_EQ(readPixel(toPx(0.5f, 0.65f / 2.f + 0.5f)), kRedPx);  // inside the triangle
    EXPECT_EQ(readPixel(toPx(0.5f, 0.5f)), kBlackPx);              // inside the hole
    m_win.swap();
}

}
#endif
