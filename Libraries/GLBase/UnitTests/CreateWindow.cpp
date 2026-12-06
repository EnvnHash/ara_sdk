#include "GLBaseUnitTestCommon.h"

namespace ara::GLBaseUnitTest::CreateWindowTest {

TEST_F(GLBaseTest, CreateWindowTest) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{1920, 1080}));

    // runLoop() destroys the window and terminates glfw on exit
    bool didRun = false;
    m_win.runLoop([&](double, double, int) {
        didRun = true;
        m_win.close();
        return false;
    });
    m_winCreated = false;

    EXPECT_TRUE(didRun);
}

}
