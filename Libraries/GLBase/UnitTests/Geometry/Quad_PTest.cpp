#include "GeometryTestCommon.h"

#include <GeoPrimitives/Quad_P.h>

namespace ara::GLBaseUnitTest::Quad_PTest {

using namespace Geometry;
using Quad_PTest = GLBaseTest;

/// Quad_P lies in the xz plane (rotated by -90 deg around x), this brings it back into the xy plane
static const glm::mat4 kToXY = glm::rotate(glm::half_pi<float>(), glm::vec3(1.f, 0.f, 0.f));

static std::vector<glm::vec2> texCoords(Quad_P& q) {
    const auto& t = *q.m_mesh->getTexCoords();
    std::vector<glm::vec2> out;
    for (size_t i = 0; i + 1 < t.size(); i += 2) out.emplace_back(t[i], t[i + 1]);
    return out;
}

TEST_F(Quad_PTest, Geometry) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    const glm::vec2 t0{0.25f, 0.f}, t1{0.5f, 1.f / 3.f};
    Quad_P          q({1.f, 2.f, 3.f}, {2.f, 1.f}, 0.5f, glm::vec3(0.f), t0, t1);
    ASSERT_EQ(q.getNrVert(), 6);

    // upper left, lower left, lower right, lower right, upper right, upper left; local (x, y) -> world (x, dist, -y)
    const auto pos = meshVec3(*q.m_mesh);
    EXPECT_EQ(readAttrib<3>(*q.m_vao, CoordType::Position, 6), pos);
    const std::array<glm::vec2, 6> corners{{{-1, 0.5f}, {-1, -0.5f}, {1, -0.5f}, {1, -0.5f}, {1, 0.5f}, {-1, 0.5f}}};
    for (int i = 0; i < 6; i++) {
        EXPECT_NEAR(glm::distance(pos[i], glm::vec3(1.f + corners[i].x, 2.f + 0.5f, 3.f - corners[i].y)), 0.f, 1e-5f) << i;
    }

    // texture coordinates, flipped vertically by default
    const std::array<glm::vec2, 6> flipped{{{t0.x, 1 - t0.y}, {t0.x, 1 - t1.y}, {t1.x, 1 - t1.y}, {t1.x, 1 - t1.y},
                                            {t1.x, 1 - t0.y}, {t0.x, 1 - t0.y}}};
    const auto tex = texCoords(q);
    ASSERT_EQ(tex.size(), 6u);
    for (int i = 0; i < 6; i++) EXPECT_EQ(tex[i], flipped[i]) << i;

    Quad_P     nf({}, {2.f, 1.f}, 0.f, glm::vec3(0.f), t0, t1, false);
    const std::array<glm::vec2, 6> straight{{{t0.x, t1.y}, {t0.x, t0.y}, {t1.x, t0.y}, {t1.x, t0.y}, {t1.x, t1.y},
                                             {t0.x, t1.y}}};
    const auto texNf = texCoords(nf);
    for (int i = 0; i < 6; i++) EXPECT_EQ(texNf[i], straight[i]) << i;
}

TEST_F(Quad_PTest, ObjId) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    Quad_P::Set set;
    Quad_P::CreateCubeMap(set, {1.f, 2.f, 3.f}, 2.f);
    ASSERT_EQ(set.size(), 6u);
    for (int i = 0; i < 6; i++) EXPECT_EQ(set[i]->setObjId(10 + i), 10 + i);
    EXPECT_EQ(set[3]->getObjId(), 13);
    EXPECT_EQ(set.GetIndexByObjId(14), 4);
    EXPECT_EQ(set.GetIndexByObjId(99), -1);
}

TEST_F(Quad_PTest, CubeMapFaces) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    const glm::vec3 center{1.f, 2.f, 3.f};
    Quad_P::Set     set;
    Quad_P::CreateCubeMap(set, center, 2.f);

    // each face is centered at a different side of the cube (distance 1 along +-x, +-y, +-z)
    std::set<std::array<int, 3>> dirs;
    for (auto& q : set) {
        glm::vec3 c(0.f);
        for (auto& p : meshVec3(*q->m_mesh)) c += p / 6.f;
        const auto d = c - center;
        EXPECT_NEAR(glm::length(d), 1.f, 1e-5f);
        dirs.insert({static_cast<int>(std::round(d.x)), static_cast<int>(std::round(d.y)), static_cast<int>(std::round(d.z))});
    }
    EXPECT_EQ(dirs.size(), 6u);
}

TEST_F(Quad_PTest, Render) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    Quad_P          q({}, {1.f, 1.f}, 0.f, glm::vec3(0.f), {0.f, 0.f}, {1.f, 1.f});
    q.setColor(kRed);
    renderWith(shCol, [&] { q.draw(); }, kToXY);
    EXPECT_EQ(pixelAtNdc(0.f, 0.f), kRedPx);
    EXPECT_EQ(pixelAtNdc(-0.4f, 0.4f), kRedPx);
    EXPECT_EQ(pixelAtNdc(0.4f, -0.4f), kRedPx);
    EXPECT_EQ(pixelAtNdc(0.6f, 0.f), kBlackPx);
}

// bug: the color is stored in m_Color, but the VAO's static color is set from GeoPrimitive::m_color (transparent black)
TEST_F(Quad_PTest, DISABLED_ColorParameter) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    Quad_P          q({}, {1.f, 1.f}, 0.f, glm::vec3(0.f), {0.f, 0.f}, {1.f, 1.f}, true, kRed);
    renderWith(shCol, [&] { q.draw(); }, kToXY);
    EXPECT_EQ(pixelAtNdc(0.f, 0.f), kRedPx);
}

// bug: the normal is only transformed by the euler rotation, not by the additional -90 deg x-rotation of the positions
TEST_F(Quad_PTest, DISABLED_NormalPerpendicularToFace) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    Quad_P     q({}, {1.f, 1.f}, 0.f, glm::vec3(0.f), {0.f, 0.f}, {1.f, 1.f});
    const auto pos = meshVec3(*q.m_mesh);
    const auto nor = meshVec3(*q.m_mesh, CoordType::Normal);
    const auto faceN = glm::normalize(glm::cross(pos[1] - pos[0], pos[2] - pos[0]));
    EXPECT_NEAR(std::abs(glm::dot(faceN, nor[0])), 1.f, 1e-5f);
}

}  // namespace ara::GLBaseUnitTest::Quad_PTest
