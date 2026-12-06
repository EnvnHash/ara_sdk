#include "GeometryTestCommon.h"

#include <GeoPrimitives/Cube.h>
#include <GeoPrimitives/Line.h>
#include <GeoPrimitives/Quad_P.h>

// GeoPrimitive is abstract, its common functionality is tested through Line and Quad_P (mesh based) and Cube (no mesh)
namespace ara::GLBaseUnitTest::GeoPrimitiveTest {

using namespace Geometry;
using GeoPrimitiveTest = GLBaseTest;

/// 3 point line from (-1,0,0) to (1,0,0)
static std::unique_ptr<Line> makeLine() { return std::make_unique<Line>(3, kRed); }

static std::vector<glm::vec3> gpuPos(GeoPrimitive& g) {
    return readAttrib<3>(*g.m_vao, CoordType::Position, g.getNrVert());
}

TEST_F(GeoPrimitiveTest, TransformsUpdateMeshAndVbo) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    auto line = makeLine();
    line->translate({0.f, 0.5f, 0.f});
    EXPECT_EQ(gpuPos(*line), (std::vector<glm::vec3>{{-1, 0.5f, 0}, {0, 0.5f, 0}, {1, 0.5f, 0}}));

    line->scale({0.5f, 2.f, 1.f});  // transforms are cumulative
    EXPECT_EQ(gpuPos(*line), (std::vector<glm::vec3>{{-0.5f, 1, 0}, {0, 1, 0}, {0.5f, 1, 0}}));
    EXPECT_EQ(meshVec3(*line->m_mesh), gpuPos(*line));

    // rotate also transforms normals
    Quad_P q({}, {2.f, 2.f}, 0.f, glm::vec3(0.f), {0.f, 0.f}, {1.f, 1.f});
    q.rotate(glm::half_pi<float>(), 1.f, 0.f, 0.f);  // n (0,0,1) -> (0,-1,0)
    const auto nor = readAttrib<3>(*q.m_vao, CoordType::Normal, 6);
    for (const auto& n : nor) EXPECT_NEAR(glm::distance(n, glm::vec3(0, -1, 0)), 0.f, 1e-5f);
    for (const auto& p : gpuPos(q)) EXPECT_NEAR(p.z, 0.f, 1e-5f);  // xz plane -> xy plane

    // primitives without a mesh ignore transforms
    Cube cube;
    cube.translate({1.f, 1.f, 1.f});
    EXPECT_EQ(cube.m_mesh, nullptr);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(GeoPrimitiveTest, ColorAndPartialDraw) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    auto            line = makeLine();
    const auto      pvm  = glm::translate(glm::vec3(0.f, 1.f / static_cast<float>(kWinSize.y), 0.f));
    line->setColor({0.f, 0.f, 1.f, 1.f});
    EXPECT_EQ(line->m_color, glm::vec4(0, 0, 1, 1));

    // draw only the first segment (-1|0)
    renderWith(shCol, [&] { line->draw(GL_LINE_STRIP, 0, 2, nullptr, GL_LINES); }, pvm);
    EXPECT_EQ(readPixel({16, 32}), kBluePx);
    EXPECT_EQ(readPixel({48, 32}), kBlackPx);

    // alpha replaces only the alpha channel of the static color
    line->setAlpha(0.f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    renderWith(shCol, [&] { line->draw(GL_LINE_STRIP); }, pvm);
    glDisable(GL_BLEND);
    EXPECT_EQ(readPixel({16, 32}), kBlackPx);
}

TEST_F(GeoPrimitiveTest, MapBuffer) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    auto line = makeLine();
    auto ptr  = static_cast<GLfloat*>(line->getMapBuffer(CoordType::Position));
    ASSERT_NE(ptr, nullptr);
    ptr[0] = -0.25f;  // x of the first vertex
    line->unMapBuffer();
    EXPECT_EQ(gpuPos(*line)[0], glm::vec3(-0.25f, 0.f, 0.f));
    EXPECT_THROW(line->getMapBuffer(CoordType::TexCoord), std::runtime_error);  // not in the format
}

}  // namespace ara::GLBaseUnitTest::GeoPrimitiveTest
