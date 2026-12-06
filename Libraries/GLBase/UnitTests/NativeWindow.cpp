#include "GLBaseUnitTestCommon.h"
#include <WindowManagement/GLWindow.h>

namespace ara::GLBaseUnitTest::NativeWindow {

TEST_F(GLBaseTest, NativeWindow) {
    GLWindow win;

    // set a draw function otherwise the window will be transparent
    win.setDrawFunc([](double, double, int) {
        glClearColor(0.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        return true;
    });

    ASSERT_TRUE(win.create(glWinPar{.decorated = true, .shift = {100, 100}, .size = {1920, 1080}}));
    win.draw();  // execute the draw function once (normally startDrawThread would be used)
    win.destroy();
}

}
