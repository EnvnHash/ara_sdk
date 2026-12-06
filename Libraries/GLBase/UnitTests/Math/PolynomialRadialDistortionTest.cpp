#include "GLBaseUnitTestCommon.h"
#include <Utils/Stereo/PolynomialRadialDistortion.h>

namespace ara::GLBaseUnitTest::PolynomialRadialDistortionTest {

using P = std::array<float, 2>;

static void expectNear(const P& a, const P& b, float eps) {
    EXPECT_NEAR(a[0], b[0], eps) << a[0] << ", " << a[1] << " vs " << b[0] << ", " << b[1];
    EXPECT_NEAR(a[1], b[1], eps) << a[0] << ", " << a[1] << " vs " << b[0] << ", " << b[1];
}

TEST(PolynomialRadialDistortionTest, DistortKnownValues) {
    // p' = p * (1 + K1 r^2 + K2 r^4)
    const PolynomialRadialDistortion d({0.1f, 0.2f});
    expectNear(d.Distort({0.3f, 0.4f}), P{0.3f * 1.0375f, 0.4f * 1.0375f}, 1e-6f);  // r^2 = 0.25
    expectNear(d.Distort({0.f, 0.f}), P{0.f, 0.f}, 0.f);
    expectNear(PolynomialRadialDistortion({0.5f}).Distort({-1.f, 0.f}), P{-1.5f, 0.f}, 1e-6f);
    expectNear(PolynomialRadialDistortion({}).Distort({0.7f, -2.f}), P{0.7f, -2.f}, 0.f);  // no coefficients
}

TEST(PolynomialRadialDistortionTest, InverseRoundTrip) {
    const PolynomialRadialDistortion d({0.441f, 0.156f});  // cardboard v1
    for (const P p : {P{0.1f, 0.f}, P{0.f, -0.5f}, P{0.3f, 0.4f}, P{-0.6f, 0.2f}, P{0.8f, 0.8f}}) {
        const P inv = d.DistortInverse(p);
        expectNear(d.Distort(inv), p, 1e-3f);
        expectNear(d.DistortInverse(d.Distort(p)), p, 1e-3f);
        // the direction is preserved, only the radius changes
        EXPECT_NEAR(p[0] * inv[1] - p[1] * inv[0], 0.f, 1e-5f);
        EXPECT_LT(std::hypot(inv[0], inv[1]), std::hypot(p[0], p[1]));  // positive coefficients -> barrel
    }
    expectNear(d.DistortInverse({0.f, 0.f}), P{0.f, 0.f}, 0.f);
}

}  // namespace ara::GLBaseUnitTest::PolynomialRadialDistortionTest
