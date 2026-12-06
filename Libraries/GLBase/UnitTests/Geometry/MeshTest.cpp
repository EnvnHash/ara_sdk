#include "GeometryTestCommon.h"

namespace ara::GLBaseUnitTest::MeshTest {

using namespace Geometry;

/// mesh with a single triangle (0,0,0) (1,0,0) (0,1,0), normals +z. Mesh is not copyable (m_allCoords points to
/// its own members), so it is returned on the heap
static std::unique_ptr<Mesh> makeTriangle() {
    auto    m      = std::make_unique<Mesh>("position:3f,normal:3f");
    GLfloat pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    GLfloat nor[9] = {0, 0, 1, 0, 0, 1, 0, 0, 1};
    m->push_back_positions(pos, 9);
    m->push_back_normals(nor, 9);
    return m;
}

TEST(MeshTest, PushBackAndAccess) {
    auto  mp = makeTriangle();
    auto& m  = *mp;
    EXPECT_STREQ(m.getFormat(), "position:3f,normal:3f");
    EXPECT_EQ(m.getNrPositions(), 3);
    EXPECT_EQ(m.getNrAttributes(), 2);
    EXPECT_EQ(m.getSize(CoordType::Position), 9);
    EXPECT_EQ(m.getByteSize(CoordType::Normal), 9 * 4);
    EXPECT_EQ(m.getTotalByteSize(), 18 * 4);
    EXPECT_EQ(m.getVec3(CoordType::Position, 1), glm::vec3(1, 0, 0));
    EXPECT_EQ(m.getVec3(CoordType::Normal, 2), glm::vec3(0, 0, 1));
    EXPECT_EQ(m.getVec3(CoordType::TexCoord, 0), glm::vec3(0.f));  // unused type
    EXPECT_FALSE(m.hasTexCoords());
    EXPECT_FALSE(m.usesIndices());
    EXPECT_FALSE(m.usesIntrl());
    EXPECT_EQ(m.getPtr(CoordType::TexCoord), nullptr);
    EXPECT_EQ(m.getPtr(CoordType::Position), m.getPositionPtr());
}

TEST(MeshTest, Indices) {
    Mesh     m;
    GLushort s[3] = {0, 1, 2};
    m.push_back_indices(s, 3);
    EXPECT_TRUE(m.usesIndices());
    EXPECT_FALSE(m.usesUintIndices());
    EXPECT_EQ(m.getNrIndices(), 3);
    EXPECT_EQ(m.getByteSizeInd(), 3 * 2);
    EXPECT_EQ(m.getIndex(2), 2);
    EXPECT_EQ(m.getIndex(5), 0);  // out of range

    Mesh   mu;
    GLuint u[4] = {3, 2, 1, 0};
    mu.push_back_indices(u, 4);
    EXPECT_TRUE(mu.usesUintIndices());
    EXPECT_EQ(mu.getNrIndices(), 4);
    EXPECT_EQ(mu.getByteSizeInd(), 4 * 4);
    EXPECT_EQ(mu.getIndiceUintPtr()[0], 3u);

    mu.clear_indices();
    EXPECT_EQ(mu.getNrIndices(), 0);
}

TEST(MeshTest, Transform) {
    auto t = makeTriangle();
    t->translate({1.f, 2.f, 3.f});
    EXPECT_EQ(t->getVec3(CoordType::Position, 1), glm::vec3(2, 2, 3));
    EXPECT_EQ(t->getVec3(CoordType::Normal, 1), glm::vec3(0, 0, 1));  // translation doesn't touch normals

    auto s = makeTriangle();
    s->scale({2.f, 3.f, 4.f});
    EXPECT_EQ(s->getVec3(CoordType::Position, 2), glm::vec3(0, 3, 0));

    auto r = makeTriangle();
    r->rotate(glm::half_pi<float>(), 1.f, 0.f, 0.f);  // +z normal -> -y, +y position -> +z
    EXPECT_NEAR(glm::distance(r->getVec3(CoordType::Position, 2), glm::vec3(0, 0, 1)), 0.f, 1e-5f);
    EXPECT_NEAR(glm::distance(r->getVec3(CoordType::Normal, 0), glm::vec3(0, -1, 0)), 0.f, 1e-5f);
}

TEST(MeshTest, CalcNormals) {
    Mesh    m("position:3f,normal:3f");
    GLfloat pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    m.push_back_positions(pos, 9);
    m.calcNormals();
    ASSERT_EQ(m.getNormals()->size(), 9u);
    for (int i = 0; i < 3; i++) {
        // the triangle lies in the xy plane, so its normal must be the (unit) z-axis
        auto n = m.getVec3(CoordType::Normal, i);
        EXPECT_FLOAT_EQ(std::abs(n.z), 1.f);
        EXPECT_FLOAT_EQ(n.x, 0.f);
        EXPECT_FLOAT_EQ(n.y, 0.f);
    }
}

TEST(MeshTest, ResizeAndStatic) {
    Mesh m;
    m.resize(CoordType::TexCoord, 5);
    EXPECT_EQ(m.getSize(CoordType::TexCoord), 10);
    EXPECT_TRUE(m.hasTexCoords());

    EXPECT_FALSE(m.usesStaticColor());
    m.setStaticColor(1.f, 0.5f, 0.25f, 1.f);
    m.setStaticColor(0.f, 0.5f, 0.25f, 1.f);
    EXPECT_TRUE(m.usesStaticColor());
    EXPECT_EQ(*m.getStaticColor(), (std::vector<GLfloat>{0.f, 0.5f, 0.25f, 1.f}));

    m.setStaticNormal({0.f, 1.f, 0.f});
    EXPECT_TRUE(m.usesStaticNormal());
    EXPECT_EQ(*m.getStaticNormal(), (std::vector<GLfloat>{0.f, 1.f, 0.f}));
}

TEST(MeshTest, InterleavedMode) {
    Mesh    im;
    GLfloat data[6] = {1, 2, 3, 4, 5, 6};
    im.push_back(data, 6);
    EXPECT_TRUE(im.usesIntrl());
    EXPECT_EQ(im.getNrVertIntrl(), 6);
    im.push_back_positions(data, 3);  // mixing modes is rejected
    EXPECT_TRUE(im.getPositions()->empty());
}

// bug: getPtrInterleaved() iterates up to CoordType::Count, but m_allCoords only has 4 entries -> out of bounds
TEST(MeshTest, DISABLED_GetPtrInterleaved) {
    auto        mp    = makeTriangle();
    const auto* intrl = static_cast<GLfloat*>(mp->getPtrInterleaved());
    EXPECT_EQ(mp->getNrVertIntrl(), 18);
    // per vertex: position, normal
    EXPECT_EQ(std::vector<GLfloat>(intrl + 6, intrl + 12), (std::vector<GLfloat>{1, 0, 0, 0, 0, 1}));
}

TEST(MeshTest, GenTexCoordPlaneProjectionSpansUnitSquare) {
    Mesh    m("position:3f,texCoord:2f");
    GLfloat pos[9] = {1, 1, 0, 3, 1, 0, 1, 3, 0};
    m.push_back_positions(pos, 9);
    m.genTexCoord(texCordGenType::PlaneProjection);
    const auto& tc = *m.getTexCoords();
    ASSERT_EQ(tc.size(), 6u);
    for (int c = 0; c < 2; c++) {
        EXPECT_FLOAT_EQ(std::min({tc[c], tc[2 + c], tc[4 + c]}), 0.f);
        EXPECT_FLOAT_EQ(std::max({tc[c], tc[2 + c], tc[4 + c]}), 1.f);
    }
}

// bug: plane normal is computed as cross(p0, p1) of the positions instead of the edges -> NaN if p0 is the origin
TEST(MeshTest, DISABLED_GenTexCoordPlaneProjectionAtOrigin) {
    Mesh    m("position:3f,texCoord:2f");
    GLfloat pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    m.push_back_positions(pos, 9);
    m.genTexCoord(texCordGenType::PlaneProjection);
    for (auto t : *m.getTexCoords()) {
        EXPECT_FALSE(std::isnan(t));
    }
}

// bug: invertNormals() sets z to -1 instead of negating it
TEST(MeshTest, DISABLED_InvertNormals) {
    Mesh    m("position:3f,normal:3f");
    GLfloat pos[3] = {0, 0, 0};
    GLfloat nor[3] = {0, 0, -1};
    m.push_back_positions(pos, 3);
    m.push_back_normals(nor, 3);
    m.invertNormals();
    EXPECT_EQ(m.getVec3(CoordType::Normal, 0), glm::vec3(0, 0, 1));
}

// bug: setVec3() writes vec.x into all three components
TEST(MeshTest, DISABLED_SetVec3) {
    auto  mp = makeTriangle();
    auto& m  = *mp;
    m.setVec3(CoordType::Position, 1, {4.f, 5.f, 6.f});
    EXPECT_EQ(m.getVec3(CoordType::Position, 1), glm::vec3(4, 5, 6));
}

// bug: getColors() returns the texCoord vector
TEST(MeshTest, DISABLED_GetColors) {
    Mesh    m;
    GLfloat col[4] = {1, 0, 0, 1};
    m.push_back_colors(col, 4);
    EXPECT_EQ(*m.getColors(), (std::vector<GLfloat>{1, 0, 0, 1}));
}

// bug: init() splits the whole format string by ':' instead of each entry, so component sizes are never parsed
TEST(MeshTest, DISABLED_FormatComponentSizes) {
    Mesh    m("position:2f,normal:3f");
    GLfloat pos[4] = {0, 0, 1, 1};
    m.push_back_positions(pos, 4);
    EXPECT_EQ(m.getNrPositions(), 2);
}

// bug: Mesh has no copy constructor but m_allCoords holds pointers to its own members, so a copy writes into the source
TEST(MeshTest, DISABLED_CopyIsIndependent) {
    auto    src = makeTriangle();
    Mesh    cpy(*src);
    GLfloat pos[3] = {5, 5, 5};
    cpy.push_back_positions(pos, 3);
    EXPECT_EQ(src->getNrPositions(), 3);
    EXPECT_EQ(cpy.getNrPositions(), 4);
}

}  // namespace ara::GLBaseUnitTest::MeshTest
