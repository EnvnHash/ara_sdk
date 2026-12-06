#include "GLBaseUnitTestCommon.h"
#include <Utils/Stereo/StereoScreenParams.h>

namespace ara::GLBaseUnitTest::StereoScreenParamsTest {

TEST(StereoScreenParamsTest, ScreenSizeInMeters) {
    StereoScreenParams p{.m_xdpi = 400.f, .m_ydpi = 200.f, .m_screen_size = {2000.f, 1000.f}};
    const auto m = p.getScreenSizeInMeters();  // 5 inch x 5 inch
    EXPECT_FLOAT_EQ(m.x, 5.f * 0.0254f);
    EXPECT_FLOAT_EQ(m.y, 5.f * 0.0254f);

    p.m_screen_size = {};
    EXPECT_EQ(p.getScreenSizeInMeters(), glm::vec2(0.f));
}

}  // namespace ara::GLBaseUnitTest::StereoScreenParamsTest
