#include "GLBaseUnitTestCommon.h"
#include <GlbCommon/CatmullCentri.h>

namespace ara::GLBaseUnitTest::CatmullCentriTest {

using namespace glm;

static void expectVecNear(const vec2& a, const vec2& b, float eps = 1e-4f) {
    EXPECT_NEAR(a.x, b.x, eps) << to_string(a) << " vs " << to_string(b);
    EXPECT_NEAR(a.y, b.y, eps) << to_string(a) << " vs " << to_string(b);
}

static vec2 pointAt(SplineSegment& seg, float t) {
    vec2 p{};
    catmullRomCentriGetPoint(seg, p, t);
    vec2 p2{};
    catmullRomCentriGetPoint(&seg, p2, t);
    EXPECT_EQ(p, p2);  // pointer and reference overloads are identical
    return p;
}

TEST(CatmullCentriTest, GetPointEvaluatesCubic) {
    SplineSegment seg{.a = {1, 2}, .b = {-1, 0}, .c = {3, 1}, .d = {5, -2}};
    expectVecNear(pointAt(seg, 0.f), seg.d);
    expectVecNear(pointAt(seg, 1.f), seg.a + seg.b + seg.c + seg.d);
    expectVecNear(pointAt(seg, 0.5f), seg.a * 0.125f + seg.b * 0.25f + seg.c * 0.5f + seg.d);
}

/// all coefficient functions must produce a segment that starts at points[1] and ends at points[2]
TEST(CatmullCentriTest, SegmentInterpolatesInnerPoints) {
    std::vector<vec2> pts{{-1, 0.5f}, {0, 0}, {2, 1}, {3, 3}};
    vec2*             ptrs[4]{&pts[0], &pts[1], &pts[2], &pts[3]};

    std::vector<SplineSegment> segs(4);
    catmullRomCentriCalcCoeff(segs[0], ptrs, 0.f);
    catmullRomCentriCalcCoeff(segs[1], ptrs, 0.5f);
    catmullRomCentriCalcCoeff2(segs[2], ptrs);
    catmullRomCentriCalcCoeff2(&segs[3], &pts);

    for (auto& s : segs) {
        expectVecNear(pointAt(s, 0.f), pts[1]);
        expectVecNear(pointAt(s, 1.f), pts[2]);
    }

    // both overloads of catmullRomCentriCalcCoeff2 are the same algorithm
    for (const float t : {0.25f, 0.5f, 0.75f}) {
        expectVecNear(pointAt(segs[2], t), pointAt(segs[3], t), 1e-5f);
    }

    // tension 1 removes the tangents -> plain cubic hermite with zero tangents, symmetric midpoint
    SplineSegment tight{};
    catmullRomCentriCalcCoeff(tight, ptrs, 1.f);
    expectVecNear(pointAt(tight, 0.5f), (pts[1] + pts[2]) * 0.5f);
}

TEST(CatmullCentriTest, CollinearEquidistantPointsGiveStraightLine) {
    std::vector<vec2> pts{{0, 0}, {1, 2}, {2, 4}, {3, 6}};
    vec2*             ptrs[4]{&pts[0], &pts[1], &pts[2], &pts[3]};
    SplineSegment     s0{}, s1{};
    catmullRomCentriCalcCoeff(s0, ptrs, 0.f);
    catmullRomCentriCalcCoeff2(s1, ptrs);
    for (auto* s : {&s0, &s1}) {
        for (const float t : {0.f, 0.25f, 0.5f, 0.75f, 1.f}) {
            expectVecNear(pointAt(*s, t), mix(pts[1], pts[2], t));
        }
    }
}

TEST(CatmullCentriTest, CatmullRomCentriResampling) {
    std::vector<vec2> in{{0, 0}, {1, 1}, {2, 0}, {3, 1}, {4, 0}};
    for (const int mode : {0, 1}) {
        for (const unsigned dst : {8u, 40u}) {
            std::vector<vec2> out;
            catmullRomCentri(in, out, dst, 0.f, mode);
            ASSERT_EQ(out.size(), dst);
            expectVecNear(out.front(), in.front());
            expectVecNear(out.back(), in.back());
            // every input point is hit at the start of its segment
            const unsigned perSeg = dst / (static_cast<unsigned>(in.size()) - 1);
            for (unsigned s = 0; s < in.size() - 1; s++) {
                expectVecNear(out[s * perSeg], in[s]);
            }
            // the curve stays within a reasonable band around the input
            for (const auto& p : out) {
                EXPECT_GE(p.x, -0.01f);
                EXPECT_LE(p.x, 4.01f);
                EXPECT_GT(p.y, -0.5f);
                EXPECT_LT(p.y, 1.5f);
            }
        }
    }
}

}  // namespace ara::GLBaseUnitTest::CatmullCentriTest
