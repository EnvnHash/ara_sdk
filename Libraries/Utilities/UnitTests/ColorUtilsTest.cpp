#include <UtilityUnitTestCommon.h>
#include <color_utils.h>

namespace ara {

namespace {

void expectRgba(float h, float s, float l, float a, std::array<float, 4> expected) {
    std::array<float, 4> rgba{};
    EXPECT_TRUE(hsla2rgba(rgba.data(), h, s, l, a));
    for (int i = 0; i < 4; ++i) {
        EXPECT_NEAR(rgba[i], expected[i], 1e-5f) << "h=" << h << " component " << i;
    }
}

}  // namespace

TEST(ColorUtilsTest, PrimaryAndSecondaryHues) {
    expectRgba(0.f, 1.f, 0.5f, 1.f, {1.f, 0.f, 0.f, 1.f});    // red
    expectRgba(60.f, 1.f, 0.5f, 1.f, {1.f, 1.f, 0.f, 1.f});   // yellow
    expectRgba(120.f, 1.f, 0.5f, 1.f, {0.f, 1.f, 0.f, 1.f});  // green
    expectRgba(180.f, 1.f, 0.5f, 1.f, {0.f, 1.f, 1.f, 1.f});  // cyan
    expectRgba(240.f, 1.f, 0.5f, 1.f, {0.f, 0.f, 1.f, 1.f});  // blue
    expectRgba(300.f, 1.f, 0.5f, 1.f, {1.f, 0.f, 1.f, 1.f});  // magenta
}

TEST(ColorUtilsTest, IntermediateHue) {
    expectRgba(30.f, 1.f, 0.5f, 1.f, {1.f, 0.5f, 0.f, 1.f});  // orange
    expectRgba(210.f, 1.f, 0.5f, 1.f, {0.f, 0.5f, 1.f, 1.f});
}

TEST(ColorUtilsTest, GreyscaleIgnoresHue) {
    expectRgba(0.f, 0.f, 0.f, 1.f, {0.f, 0.f, 0.f, 1.f});
    expectRgba(123.f, 0.f, 1.f, 1.f, {1.f, 1.f, 1.f, 1.f});
    expectRgba(250.f, 0.f, 0.5f, 1.f, {0.5f, 0.5f, 0.5f, 1.f});
}

TEST(ColorUtilsTest, SaturationAndLightness) {
    expectRgba(0.f, 0.5f, 0.5f, 1.f, {0.75f, 0.25f, 0.25f, 1.f});
    expectRgba(120.f, 1.f, 0.25f, 1.f, {0.f, 0.5f, 0.f, 1.f});
    expectRgba(240.f, 1.f, 0.75f, 1.f, {0.5f, 0.5f, 1.f, 1.f});
}

TEST(ColorUtilsTest, AlphaIsPassedThrough) {
    expectRgba(0.f, 1.f, 0.5f, 0.25f, {1.f, 0.f, 0.f, 0.25f});
}

}  // namespace ara
