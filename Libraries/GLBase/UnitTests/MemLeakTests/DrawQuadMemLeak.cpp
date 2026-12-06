#include "GLBaseUnitTestCommon.h"

namespace ara::GLBaseUnitTest::DrawQuadMemLeak {

TEST_F(GLBaseTest, DrawQuadMemLeak) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{1920, 1080}));

#ifdef _WIN32
    _CrtMemState sOld, sNew, sDiff;
    _CrtMemCheckpoint(&sOld);  // take a snapshot
#endif
    bool didFindMemLeak = false;
    for (int i = 0; i < 10; i++) {
        makeQuad().reset();
        m_win.swap();
#ifdef _WIN32
        didFindMemLeak = checkMemLeak(sNew, sOld, sDiff);
#endif
    }

    EXPECT_FALSE(didFindMemLeak);
}

}
