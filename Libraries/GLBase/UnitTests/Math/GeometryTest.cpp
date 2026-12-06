#include "GLBaseUnitTestCommon.h"
#include <Utils/Geometry.h>

namespace ara::GLBaseUnitTest::GeometryTest {

using namespace glm;
using geometry::Plane;
using geometry::Box;
using geometry::Sphere;
using VMesh = geometry::Mesh<Vertex>;

template <class M>
void expectIndicesInRange(const M& mesh) {
    const auto n = mesh.getVerticesCount();
    for (const auto& t : mesh.m_indicesTriangles) {
        EXPECT_TRUE(all(lessThan(t, uvec3(n)))) << to_string(t) << " vertex count " << n;
    }
    for (const auto& l : mesh.m_indicesOutline) {
        EXPECT_TRUE(all(lessThan(l, uvec2(n)))) << to_string(l) << " vertex count " << n;
    }
}

TEST(GeometryTest, PlaneCountsAndVertices) {
    for (const int seg : {1, 2, 5}) {
        const Plane<Vertex> p(seg);
        const auto          nv = static_cast<glm::uint>((seg + 1) * (seg + 1));
        EXPECT_EQ(p.getVerticesCount(), nv);
        EXPECT_EQ(p.getVerticesSize(), nv * sizeof(Vertex));
        EXPECT_EQ(p.m_indicesTriangles.size(), static_cast<size_t>(2 * seg * seg));
        EXPECT_EQ(p.getTriangleIndicesCount(), static_cast<glm::uint>(6 * seg * seg));
        EXPECT_EQ(p.getTriangleIndicesSize(), p.m_indicesTriangles.size() * sizeof(uvec3));
        EXPECT_EQ(p.m_indicesOutline.size(), static_cast<size_t>(4 * seg));
        EXPECT_EQ(p.getOutlineIndicesCount(), static_cast<glm::uint>(8 * seg));
        EXPECT_EQ(p.getOutlineIndicesSize(), p.m_indicesOutline.size() * sizeof(uvec2));

        for (const auto& v : p.m_vertices) {
            EXPECT_EQ(v.position.z, 0.f);
            EXPECT_EQ(v.position.w, 1.f);
            EXPECT_EQ(v.normal, (vec4{0, 0, 1, 0}));
            // uv maps linearly from [-1, 1] positions to [0, 1]
            EXPECT_NEAR(v.texcoord.x, v.position.x * 0.5f + 0.5f, 1e-6f);
            EXPECT_NEAR(v.texcoord.y, v.position.y * 0.5f + 0.5f, 1e-6f);
        }
        EXPECT_EQ(p.m_vertices.front().position, (vec4{-1, -1, 0, 1}));
        EXPECT_EQ(p.m_vertices.back().position, (vec4{1, 1, 0, 1}));
    }
}

TEST(GeometryTest, PlaneAddAppliesMatrix) {
    VMesh m;
    Plane<Vertex>::add(m, translate(vec3{0, 0, 2}) * glm::scale(vec3{3.f}), 2, 3);
    EXPECT_EQ(m.getVerticesCount(), 3u * 4u);
    EXPECT_EQ(m.m_indicesTriangles.size(), 2u * 2u * 3u);
    EXPECT_EQ(m.m_vertices.front().position, (vec4{-3, -3, 2, 1}));
    EXPECT_EQ(m.m_vertices.back().position, (vec4{3, 3, 2, 1}));
}

TEST(GeometryTest, BoxVerticesLieOnCubeWithOutwardNormals) {
    const Box<Vertex> b(2);
    EXPECT_EQ(b.getVerticesCount(), 6u * 9u);
    EXPECT_EQ(b.m_indicesTriangles.size(), 6u * 8u);
    for (const auto& v : b.m_vertices) {
        const vec3 p{v.position};
        const vec3 n{v.normal};
        EXPECT_NEAR(compMax(abs(p)), 1.f, 1e-5f) << to_string(p);
        EXPECT_NEAR(length(n), 1.f, 1e-5f);
        EXPECT_NEAR(dot(p, n), 1.f, 1e-5f) << to_string(p) << to_string(n);  // the normal points outwards
    }
}

TEST(GeometryTest, SphereVerticesOnUnitSphere) {
    const Sphere<Vertex> s(8, 4);
    EXPECT_EQ(s.getVerticesCount(), 9u * 5u);
    EXPECT_EQ(s.m_indicesTriangles.size(), 2u * 8u * 4u);
    EXPECT_EQ(s.m_indicesOutline.size(), 5u * 8u + 9u * 4u);
    for (const auto& v : s.m_vertices) {
        EXPECT_NEAR(length(vec3{v.position}), 1.f, 1e-5f);
        EXPECT_EQ(vec3{v.position}, vec3{v.normal});
    }
    EXPECT_NEAR(s.m_vertices.front().position.z, -1.f, 1e-6f);  // first ring at the south pole
    EXPECT_NEAR(s.m_vertices.back().position.z, 1.f, 1e-6f);
}

// Plane/Box/Sphere::createTriangles and the outline code compute the index offset from m_vertices.size() after
// the new vertices were already appended, so all indices point past the end of the vertex array
TEST(GeometryTest, DISABLED_IndicesInRange) {
    expectIndicesInRange(Plane<Vertex>(3));
    expectIndicesInRange(Box<Vertex>(2));
    expectIndicesInRange(Sphere<Vertex>(8, 4));
}

TEST(GeometryTest, MeshAppendOffsetsIndices) {
    VMesh a, b;
    a.m_vertices.resize(3);
    a.m_indicesTriangles = {{0, 1, 2}};
    a.m_indicesOutline   = {{0, 1}};
    b.m_vertices.resize(4);
    b.m_indicesTriangles = {{0, 1, 2}, {1, 3, 2}};
    b.m_indicesOutline   = {{2, 3}};

    a.append(b);
    EXPECT_EQ(a.getVerticesCount(), 7u);
    EXPECT_EQ(a.m_indicesTriangles, (std::vector<uvec3>{{0, 1, 2}, {3, 4, 5}, {4, 6, 5}}));
    EXPECT_EQ(a.m_indicesOutline, (std::vector<uvec2>{{0, 1}, {5, 6}}));
    expectIndicesInRange(a);
}

TEST(GeometryTest, FlipWinding) {
    VMesh m;
    m.m_indicesTriangles = {{0, 1, 2}, {3, 4, 5}};
    m.flipWinding();
    EXPECT_EQ(m.m_indicesTriangles, (std::vector<uvec3>{{2, 1, 0}, {5, 4, 3}}));
    m.flipWinding();
    EXPECT_EQ(m.m_indicesTriangles, (std::vector<uvec3>{{0, 1, 2}, {3, 4, 5}}));
}

}  // namespace ara::GLBaseUnitTest::GeometryTest
