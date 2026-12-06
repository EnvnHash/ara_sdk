#include "GLBaseUnitTestCommon.h"
#include <Utils/Stereo/StereoDeviceParams.h>

namespace ara::GLBaseUnitTest::StereoDeviceParamsTest {

using D = StereoDeviceParams;

TEST(StereoDeviceParamsTest, CardboardV1Values) {
    EXPECT_FLOAT_EQ(D::screen_to_lens_distance(), cardboard::kCardboardV1ScreenToLensDistance);
    EXPECT_FLOAT_EQ(D::inter_lens_distance(), cardboard::kCardboardV1InterLensDistance);
    EXPECT_FLOAT_EQ(D::tray_to_lens_distance(), cardboard::kCardboardV1TrayToLensDistance);
    EXPECT_EQ(D::vertical_alignment(), cardboard::kCardboardV1VerticalAlignmentType);
    ASSERT_EQ(D::distortion_coefficients_size(), cardboard::kCardboardV1DistortionCoeffsSize);
    for (int i = 0; i < D::distortion_coefficients_size(); i++) {
        EXPECT_FLOAT_EQ(D::distortion_coefficients(i), cardboard::kCardboardV1DistortionCoeffs[i]);
    }
    for (int i = 0; i < 4; i++) {
        EXPECT_FLOAT_EQ(D::left_eye_field_of_view_angles(i), cardboard::kCardboardV1FovHalfDegrees[i]);
    }
}

TEST(StereoDeviceParamsTest, PlausibleRanges) {
    EXPECT_GE(D::vertical_alignment(), D::BOTTOM);
    EXPECT_LE(D::vertical_alignment(), D::TOP);
    for (const float m : {D::screen_to_lens_distance(), D::inter_lens_distance(), D::tray_to_lens_distance()}) {
        EXPECT_GT(m, 0.f);
        EXPECT_LT(m, 0.2f);  // meters
    }
    for (int i = 0; i < 4; i++) {
        EXPECT_GT(D::left_eye_field_of_view_angles(i), 0.f);
        EXPECT_LT(D::left_eye_field_of_view_angles(i), 90.f);  // half angles in degrees
    }
}

}  // namespace ara::GLBaseUnitTest::StereoDeviceParamsTest
