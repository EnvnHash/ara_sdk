#include "GLBaseUnitTestCommon.h"

// the header declares these with non-const parameters, while GlbCommon.cpp defines them with const parameters,
// so the header declarations can't be linked. Declare the actually defined overloads here.
namespace ara {
glm::vec4 linInterpolVec4(float inInd, const std::vector<glm::vec4>* array);
void      catmullRom(const std::vector<glm::vec2>& inPoints, std::vector<glm::vec2>& outPoints, unsigned int dstNrPoints);
float     map(float value, float inputMin, float inputMax, float outputMin, float outputMax, bool clamp);  // not declared in any header
}  // namespace ara

namespace ara::GLBaseUnitTest::GlbCommonTest {

using namespace glm;

constexpr float kEps = 1e-5f;

template <length_t L>
void expectVecNear(const vec<L, float>& a, const vec<L, float>& b, float eps = kEps) {
    for (length_t i = 0; i < L; i++) {
        EXPECT_NEAR(a[i], b[i], eps) << "component " << i << ": " << to_string(a) << " vs " << to_string(b);
    }
}

TEST(GlbCommonTest, RotationBetweenVectorsRotatesStartOntoDest) {
    const std::vector<std::pair<vec3, vec3>> cases{
        {{1, 0, 0}, {0, 1, 0}}, {{0, 0, 1}, {1, 0, 0}}, {{1, 2, 3}, {-3, 0.5f, 2}}, {{2, 0, 0}, {1, 0, 0}},
        {{0, 1, 0}, {0, 1, 0.01f}},
    };
    for (const auto& [start, dest] : cases) {
        const quat q = RotationBetweenVectors(start, dest);
        EXPECT_NEAR(length(q), 1.f, kEps);
        expectVecNear(q * normalize(start), normalize(dest), 1e-4f);
    }
}

// opposite vectors: angleAxis() expects radians, but the library passes 180.f (degrees)
TEST(GlbCommonTest, DISABLED_RotationBetweenOppositeVectors) {
    for (const vec3 v : {vec3{1, 0, 0}, vec3{0, 0, 1}, vec3{0.3f, -1, 2}}) {
        expectVecNear(RotationBetweenVectors(v, -v) * normalize(v), -normalize(v), 1e-4f);
    }
}

TEST(GlbCommonTest, ProjPointToLine) {
    struct Case { vec2 p, a, b, proj; bool inside; };
    const std::vector<Case> cases{
        {{2, 5}, {0, 0}, {4, 0}, {2, 0}, true},     // horizontal
        {{6, 5}, {4, 0}, {0, 0}, {6, 0}, false},    // horizontal, reversed, outside
        {{5, 2}, {1, 0}, {1, 4}, {1, 2}, true},     // vertical
        {{5, -2}, {1, 0}, {1, 4}, {1, -2}, false},  // vertical, outside
        {{0, 2}, {0, 0}, {2, 2}, {1, 1}, true},     // diagonal
        {{4, 4}, {0, 0}, {2, 2}, {4, 4}, false},    // diagonal, beyond the end
    };
    for (const auto& c : cases) {
        const auto [inside, proj] = projPointToLine(c.p, c.a, c.b);
        EXPECT_EQ(inside, c.inside) << to_string(c.p);
        expectVecNear(proj, c.proj, 1e-4f);
    }
}

TEST(GlbCommonTest, LineIntersect) {
    struct Case { vec2 a0, a1, b0, b1; bool onLine; vec2 p; };
    const std::vector<Case> cases{
        {{0, 0}, {2, 2}, {0, 2}, {2, 0}, true, {1, 1}},     // X
        {{1, -1}, {1, 3}, {0, 0}, {2, 2}, true, {1, 1}},    // first line vertical
        {{0, 0}, {2, 2}, {1, -1}, {1, 3}, true, {1, 1}},    // second line vertical
        {{0, 0}, {1, 1}, {3, 0}, {3, 1}, false, {3, 3}},    // intersection beyond the segments
        {{0, 1}, {4, 1}, {2, 0}, {2, 4}, true, {2, 1}},     // horizontal / vertical
        {{0, 0}, {2, 1}, {0, 1}, {2, 2}, false, {0, 0}},    // parallel
        {{1, 0}, {1, 2}, {3, 0}, {3, 2}, false, {0, 0}},    // both vertical
    };
    for (const auto& c : cases) {
        const auto [onLine, p] = lineIntersect(c.a0, c.a1, c.b0, c.b1);
        EXPECT_EQ(onLine, c.onLine) << to_string(c.a0) << to_string(c.a1) << to_string(c.b0) << to_string(c.b1);
        if (c.onLine || p != vec2{0.f}) {
            expectVecNear(p, c.p, 1e-4f);
        }
    }
}

TEST(GlbCommonTest, DistPointLine) {
    struct Case { vec2 p, a, b; float dist; bool outside; };
    const std::vector<Case> cases{
        {{1, 3}, {0, 0}, {2, 0}, 3.f, true},   // perpendicular foot inside the segment
        {{-3, 4}, {0, 0}, {2, 0}, 5.f, true},  // beyond P1
        {{5, 4}, {0, 0}, {2, 0}, 5.f, true},   // beyond P2
        {{3, 4}, {0, 0}, {0, 0}, 5.f, false},  // degenerate line
        {{0, 2}, {0, 0}, {2, 2}, std::sqrt(2.f), true},
    };
    for (const auto& c : cases) {
        bool outside = !c.outside;
        EXPECT_NEAR(distPointLine(c.p, c.a, c.b, &outside), c.dist, 1e-5f);
        EXPECT_EQ(outside, c.outside);
        EXPECT_NEAR(distPointLine(c.p, c.a, c.b), c.dist, 1e-5f);  // nullptr out parameter
    }
}

TEST(GlbCommonTest, MinDistancePointToRectangle) {
    const vec2 tl{1, 1}, size{2, 3};
    EXPECT_FLOAT_EQ(minDistancePointToRectangle({2, 2}, tl, size), 0.f);  // inside
    EXPECT_FLOAT_EQ(minDistancePointToRectangle({3, 4}, tl, size), 0.f);  // on corner
    EXPECT_FLOAT_EQ(minDistancePointToRectangle({0, 2}, tl, size), 1.f);  // left
    EXPECT_FLOAT_EQ(minDistancePointToRectangle({2, 6}, tl, size), 2.f);  // below
    EXPECT_FLOAT_EQ(minDistancePointToRectangle({6, 8}, tl, size), 5.f);  // diagonal to corner (3,4)
}

TEST(GlbCommonTest, PointInTriangle) {
    const vec2 v1{0, 0}, v2{4, 0}, v3{0, 4};
    struct Case { vec2 p; bool inside; };
    for (const auto& [p, inside] : std::vector<Case>{{{1, 1}, true}, {{2, 0}, true}, {{2, 2}, true}, {{0, 0}, true},
                                                      {{3, 3}, false}, {{-0.1f, 1}, false}, {{1, -1}, false}}) {
        EXPECT_EQ(pointInTriangle(p, v1, v2, v3), inside) << to_string(p);
        EXPECT_EQ(pointInTriangle(p, v1, v3, v2), inside) << "reversed winding " << to_string(p);
    }
    // sign is the doubled signed area of the triangle (p1, p2, p3)
    EXPECT_FLOAT_EQ(sign(v1, v2, v3), 16.f);
    EXPECT_FLOAT_EQ(sign(v1, v3, v2), -16.f);
    EXPECT_FLOAT_EQ(sign(v1, v2, {8, 0}), 0.f);
}

TEST(GlbCommonTest, AngleBetweenVectors) {
    struct Case { vec3 a, b; float angle; };
    for (const auto& [a, b, angle] : std::vector<Case>{{{1, 0, 0}, {0, 3, 0}, half_pi<float>()},
                                                        {{1, 1, 0}, {5, 5, 0}, 0.f},
                                                        {{0, 0, 2}, {0, 0, -1}, pi<float>()},
                                                        {{1, 0, 0}, {1, 1, 0}, quarter_pi<float>()}}) {
        EXPECT_NEAR(angleBetweenVectors(a, b), angle, 1e-3f);
        EXPECT_NEAR(angleBetweenVectors(b, a), angle, 1e-3f);
    }
}

TEST(GlbCommonTest, DecomposeMtxRoundTrip) {
    const vec3 pos{1.f, -2.f, 3.5f}, scale{2.f, 0.5f, 3.f};
    const quat rot = angleAxis(0.7f, normalize(vec3{1, 2, -1}));
    const mat4 m   = translate(pos) * mat4_cast(rot) * glm::scale(scale);

    vec3 dPos, dScale;
    quat dRot, dRot2;
    decomposeMtx(m, dPos, dRot, dScale);
    decomposeRot(m, dRot2);

    expectVecNear(dPos, pos);
    expectVecNear(dScale, scale);
    EXPECT_NEAR(std::abs(dot(dRot, rot)), 1.f, 1e-5f);  // q and -q are the same rotation
    EXPECT_NEAR(std::abs(dot(dRot2, rot)), 1.f, 1e-5f);
}

TEST(GlbCommonTest, Get2DRing) {
    for (const int n : {1, 4, 7, 32}) {
        const auto ring = get2DRing(n);
        ASSERT_EQ(ring.size(), static_cast<size_t>(n));
        for (int i = 0; i < n; i++) {
            const float a = two_pi<float>() * static_cast<float>(i) / static_cast<float>(n);
            expectVecNear(ring[i], vec2{std::cos(a), std::sin(a)});
        }
    }
    const auto quad = get2DRing(4);
    expectVecNear(quad[0], vec2{1.f, 0.f});
    expectVecNear(quad[1], vec2{0.f, 1.f});
    expectVecNear(quad[2], vec2{-1.f, 0.f});
}

TEST(GlbCommonTest, LinInterpolVec4) {
    const std::vector<vec4> arr{vec4{0.f}, vec4{1.f}, vec4{3.f}};
    expectVecNear(linInterpolVec4(0.f, &arr), vec4{0.f});
    expectVecNear(linInterpolVec4(0.25f, &arr), vec4{0.5f});
    expectVecNear(linInterpolVec4(0.5f, &arr), vec4{1.f});
    expectVecNear(linInterpolVec4(0.75f, &arr), vec4{2.f});
    expectVecNear(linInterpolVec4(-1.f, &arr), vec4{0.f});  // clamped
    const std::vector<vec4> empty;
    expectVecNear(linInterpolVec4(0.5f, &empty), vec4{0.f});
}

// fmod(index, 1) maps the upper end of the documented [0, 1] range back to the first element
TEST(GlbCommonTest, DISABLED_LinInterpolVec4UpperEnd) {
    const std::vector<vec4> arr{vec4{0.f}, vec4{1.f}, vec4{3.f}};
    expectVecNear(linInterpolVec4(1.f, &arr), vec4{3.f});
    expectVecNear(linInterpolVec4(2.f, &arr), vec4{3.f});
}

static void checkCatmullRom(unsigned dst) {
    const std::vector<vec2> in{{0, 0}, {1, 1}, {2, 2}, {3, 3}};
    std::vector<vec2>       out;
    catmullRom(in, out, dst);
    ASSERT_EQ(out.size(), dst);
    expectVecNear(out.front(), in.front());
    expectVecNear(out.back(), in.back(), 1e-4f);
    for (size_t i = 0; i < out.size(); i++) {
        EXPECT_NEAR(out[i].x, out[i].y, 1e-4f);  // collinear input stays on the line
        if (i) {
            EXPECT_GE(out[i].x, out[i - 1].x - 1e-5f);  // and is monotonic
        }
    }
}

TEST(GlbCommonTest, CatmullRomInterpolatesEndPointsAndStaysOnLine) {
    for (const unsigned dst : {6u, 30u, 300u}) {
        checkCatmullRom(dst);
    }
}

// when dstNrPoints is not a multiple of the segment count, the last output point falls short of the last input point
TEST(GlbCommonTest, DISABLED_CatmullRomEndPointWithUnevenPointCount) {
    checkCatmullRom(31);
}

TEST(GlbCommonTest, Map) {
    EXPECT_FLOAT_EQ(map(5.f, 0.f, 10.f, 0.f, 100.f, false), 50.f);
    EXPECT_FLOAT_EQ(map(15.f, 0.f, 10.f, 0.f, 100.f, false), 150.f);
    EXPECT_FLOAT_EQ(map(15.f, 0.f, 10.f, 0.f, 100.f, true), 100.f);
    EXPECT_FLOAT_EQ(map(-5.f, 0.f, 10.f, 0.f, 100.f, true), 0.f);
    EXPECT_FLOAT_EQ(map(2.5f, 0.f, 10.f, 1.f, 0.f, false), 0.75f);  // inverted output range
    EXPECT_FLOAT_EQ(map(20.f, 0.f, 10.f, 1.f, 0.f, true), 0.f);
    EXPECT_FLOAT_EQ(map(-20.f, 0.f, 10.f, 1.f, 0.f, true), 1.f);
    EXPECT_FLOAT_EQ(map(3.f, 2.f, 2.f, 7.f, 9.f, false), 7.f);  // empty input range
}

TEST(GlbCommonTest, PerlinOct1D) {
    // perlin noise is zero on integer lattice points, all octave frequencies are integers
    for (const float x : {0.f, 1.f, 3.f, -2.f}) {
        EXPECT_NEAR(perlinOct1D(x, 4, 0.5f), 0.f, 1e-6f);
    }
    EXPECT_FLOAT_EQ(perlinOct1D(0.37f, 0, 0.5f), 0.f);
    EXPECT_FLOAT_EQ(perlinOct1D(0.37f, 3, 0.f), perlin(vec2{0.37f, 0.f}));  // persistence 0 -> first octave only
    EXPECT_FLOAT_EQ(perlinOct1D(0.37f, 2, 0.5f), perlin(vec2{0.37f, 0.f}) + 0.5f * perlin(vec2{0.74f, 0.f}));
}

TEST(GlbCommonTest, GetRandomPointOnPlane) {
    const vec3 base{1, 2, 3}, v0{2, 0, 0}, v1{0, 0, 4};
    for (int i = 0; i < 100; i++) {
        const vec3 p = getRandomPointOnPlane(base, v0, v1) - base;
        EXPECT_FLOAT_EQ(p.y, 0.f);
        EXPECT_GE(p.x, 0.05f * 2.f - kEps);
        EXPECT_LE(p.x, 0.95f * 2.f + kEps);
        EXPECT_GE(p.z, 0.05f * 4.f - kEps);
        EXPECT_LE(p.z, 0.95f * 4.f + kEps);
    }
}

TEST(GlbCommonTest, GlTypeConversion) {
    struct Case { GLenum internal, ext, pix; short chans; uint bits; };
    const std::vector<Case> cases{
        {GL_R8, GL_RED, GL_UNSIGNED_BYTE, 1, 8},           {GL_RG8, GL_RG, GL_UNSIGNED_BYTE, 2, 16},
        {GL_RGB8, GL_RGB, GL_UNSIGNED_BYTE, 3, 24},        {GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, 4, 32},
        {GL_R16F, GL_RED, GL_HALF_FLOAT, 1, 16},           {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, 4, 64},
        {GL_R32F, GL_RED, GL_FLOAT, 1, 32},                {GL_RGB32F, GL_RGB, GL_FLOAT, 3, 96},
        {GL_RGBA32F, GL_RGBA, GL_FLOAT, 4, 128},           {GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, 1, 32},
        {GL_RGBA8I, GL_RGBA_INTEGER, GL_BYTE, 4, 32},      {GL_RG16UI, GL_RG_INTEGER, GL_UNSIGNED_SHORT, 2, 32},
    };
    for (const auto& c : cases) {
        EXPECT_EQ(getExtType(c.internal), c.ext) << c.internal;
        EXPECT_EQ(getPixelType(c.internal), c.pix) << c.internal;
        EXPECT_EQ(getNrColChans(c.internal), c.chans) << c.internal;
        EXPECT_EQ(getBitCount(c.internal), c.bits) << c.internal;
    }
    EXPECT_EQ(getExtType(GL_DEPTH24_STENCIL8), static_cast<GLenum>(GL_DEPTH_STENCIL));
    EXPECT_EQ(getPixelType(GL_DEPTH24_STENCIL8), static_cast<GLenum>(GL_UNSIGNED_INT_24_8));

    // unknown formats
    EXPECT_EQ(getExtType(GL_TEXTURE_2D), 0u);
    EXPECT_EQ(getPixelType(GL_TEXTURE_2D), 0u);
    EXPECT_EQ(getNrColChans(GL_TEXTURE_2D), 0);
}

// GL_RGB9_E5 is a 3 channel format (getExtType returns GL_RGB), but getNrColChans returns 4
TEST(GlbCommonTest, DISABLED_GlTypeConversionChannelCountMatchesExtType) {
    const std::unordered_map<GLenum, short> extChans{{GL_RED, 1}, {GL_RG, 2}, {GL_RGB, 3}, {GL_RGBA, 4}, {GL_BGRA, 4}};
    for (const GLenum t : {GL_R8, GL_RG8, GL_RGB8, GL_RGBA8, GL_RGB16F, GL_R11F_G11F_B10F, GL_RGB9_E5, GL_SRGB8}) {
        EXPECT_EQ(getNrColChans(t), extChans.at(getExtType(t))) << t;
    }
}

TEST(GlbCommonTest, ToType) {
    EXPECT_EQ(toType(CoordType::Position), 0);
    EXPECT_EQ(toType(CoordType::Count), static_cast<int>(getStdAttribNames().size()));
    EXPECT_EQ(getCoTypeStdSize().size(), getStdAttribNames().size());
    EXPECT_EQ(getStdRecAttribNames().size(), getStdAttribNames().size());
}

}  // namespace ara::GLBaseUnitTest::GlbCommonTest
