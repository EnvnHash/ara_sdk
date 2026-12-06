#include "GeometryTestCommon.h"

#include <Meshes/SurfaceGenerator.h>
#include <Shaders/ShaderUtils/ShaderBuffer.h>

namespace ara::GLBaseUnitTest::SurfaceGeneratorTest {

using namespace Geometry;
using SurfaceGeneratorTest = GLBaseTest;

TEST_F(SurfaceGeneratorTest, SetTypeName) {
    SurfaceGenerator sg;
    for (auto [name, type] : std::array<std::pair<const char*, SurfaceGenerator::surfaceType>, 4>{
             {{"Flat", SurfaceGenerator::FLAT},
              {"Cylinder", SurfaceGenerator::CYLINDER},
              {"Dome", SurfaceGenerator::DOME},
              {"Panadome", SurfaceGenerator::PANADOME}}}) {
        sg.setTypeName(name);
        EXPECT_EQ(sg.m_type, type) << name;
    }
    sg.setTypeName("unknown");
    EXPECT_EQ(sg.m_type, SurfaceGenerator::PANADOME);  // unchanged
}

struct Surface {
    std::vector<glm::vec3> pos, norm, tex;
    std::vector<GLuint>    ind;
};

/// downloads the generated buffers (the compute shader writes tightly packed vec3)
static Surface download(SurfaceGenerator& sg) {
    const auto nrVert = static_cast<size_t>(bufferSize(sg.m_vao->getVBO(CoordType::Position)) / sizeof(glm::vec3));
    return {readBuffer<glm::vec3>(sg.m_vao->getVBO(CoordType::Position), nrVert),
            readBuffer<glm::vec3>(sg.m_vao->getVBO(CoordType::Normal), nrVert),
            readBuffer<glm::vec3>(sg.m_vao->getVBO(CoordType::TexCoord), nrVert), readIndices(*sg.m_vao)};
}

TEST_F(SurfaceGeneratorTest, Flat) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector  shCol;
    SurfaceGenerator sg;
    sg.m_width  = 1000.f;  // mm
    sg.m_height = 500.f;
    sg.init(SurfaceGenerator::FLAT, &shCol);
    ASSERT_EQ(postGLError(), GL_NO_ERROR);

    // 0.1 vertices per mm -> 100 x 50 vertices
    const uint32_t qh = 100, qv = 50;
    auto           s  = download(sg);
    ASSERT_EQ(s.pos.size(), qh * qv);
    ASSERT_EQ(s.ind.size(), (qh - 1) * (qv - 1) * 6);

    // a grid from (-0.5|0) to (0.5|0.5) in meters, facing +z
    for (uint32_t i = 0; i < qh * qv; i++) {
        const glm::vec2 g{static_cast<float>(i % qh) / (qh - 1), static_cast<float>(i / qh) / (qv - 1)};
        EXPECT_NEAR(glm::distance(s.pos[i], glm::vec3(g.x - 0.5f, g.y * 0.5f, 0.f)), 0.f, 1e-5f) << i;
        EXPECT_EQ(s.norm[i], glm::vec3(0, 0, 1));
        EXPECT_NEAR(glm::distance(s.tex[i], glm::vec3(g, 0.f)), 0.f, 1e-5f) << i;
        if (::testing::Test::HasFailure()) break;
    }

    // first quad: two triangles
    EXPECT_EQ(std::vector<GLuint>(s.ind.begin(), s.ind.begin() + 6), (std::vector<GLuint>{0, 1, qh, qh, 1, qh + 1}));
    EXPECT_LT(*std::ranges::max_element(s.ind), qh * qv);

    renderWith(shCol, [&] { sg.m_vao->drawElements(GL_TRIANGLES); });
    EXPECT_EQ(pixelAtNdc(0.f, 0.25f), kRedPx);
    EXPECT_EQ(pixelAtNdc(-0.45f, 0.05f), kRedPx);
    EXPECT_EQ(pixelAtNdc(0.f, -0.25f), kBlackPx);
    EXPECT_EQ(pixelAtNdc(0.6f, 0.25f), kBlackPx);
}

TEST_F(SurfaceGeneratorTest, CurvedSurfaces) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;

    // cylinder: a half ring with radius 1m and height 1m
    {
        SurfaceGenerator sg;
        sg.m_radius   = 1000.f;
        sg.m_height   = 1000.f;
        sg.m_leftAng  = -90.f;
        sg.m_rightAng = 90.f;
        sg.init(SurfaceGenerator::CYLINDER, &shCol);
        auto s = download(sg);
        ASSERT_FALSE(s.pos.empty());
        for (size_t i = 0; i < s.pos.size(); i++) {
            const auto& p = s.pos[i];
            EXPECT_NEAR(glm::length(glm::vec2(p.x, p.z)), 1.f, 1e-4f) << i;
            EXPECT_LE(p.z, 1e-4f) << i;  // centered around -z
            EXPECT_GE(p.y, 0.f);
            EXPECT_LE(p.y, 1.f + 1e-5f);
            EXPECT_NEAR(glm::dot(s.norm[i], glm::normalize(glm::vec3(p.x, 0.f, p.z))), -1.f, 1e-4f) << i;  // inwards
            if (::testing::Test::HasFailure()) break;
        }
    }

    // dome: a hemisphere with radius 2m
    {
        SurfaceGenerator sg;
        sg.m_radius = 2000.f;
        sg.init(SurfaceGenerator::DOME, &shCol);
        auto s = download(sg);
        ASSERT_FALSE(s.pos.empty());
        for (size_t i = 0; i < s.pos.size(); i++) {
            EXPECT_NEAR(glm::length(s.pos[i]), 2.f, 1e-4f) << i;
            EXPECT_GE(s.pos[i].y, -1e-5f) << i;
            EXPECT_NEAR(glm::dot(s.norm[i], s.pos[i] / 2.f), -1.f, 1e-4f) << i;  // inwards
            if (::testing::Test::HasFailure()) break;
        }
    }
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(SurfaceGeneratorTest, InvalidParametersGenerateNothing) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector  shCol;
    SurfaceGenerator sg;
    sg.m_radius = 0.5f;  // curved surfaces need a radius > 1mm
    sg.init(SurfaceGenerator::DOME, &shCol);
    ASSERT_TRUE(sg.m_vao);
    EXPECT_EQ(sg.m_vao->getNrIndices(), 0u);
}

}  // namespace ara::GLBaseUnitTest::SurfaceGeneratorTest
