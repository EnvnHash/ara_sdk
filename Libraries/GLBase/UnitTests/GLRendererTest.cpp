#include "GLBaseUnitTestCommon.h"
#include <GLRenderer.h>

namespace ara::GLBaseUnitTest::GLRendererTest {

static void initAndClose(GLRenderer& rend) {
    rend.init("renderer", glm::ivec2(0, 0), glm::ivec2(1920, 1080), true);
    rend.close(true);
    std::cout << "." << std::flush;
}

TEST_F(GLBaseTest, GLRendererTest) {
    constexpr int nrIt = 10;
    GLBase glbase;
    ASSERT_TRUE(glbase.init());  // needs the resources for TestPattern to work
    glbase.startGlCallbackProcLoop();

    // directly from this thread
    for (int i = 0; i < nrIt; i++) {
        GLRenderer rend;
        rend.setGlBase(&glbase);
        initAndClose(rend);
    }
    std::cout << std::endl;

    // same via the main thread's event loop, queued from another thread
    std::thread t([&] {
        Conditional finished;
        GLRenderer rend;
        rend.setGlBase(&glbase);
        for (int i = 0; i < nrIt; i++) {
            glbase.runOnMainThread([&, i] {
                initAndClose(rend);
                if (i == nrIt - 1) {
                    finished.notify();
                }
                return true;
            });
        }
        finished.wait(0);
        glbase.getWinMan()->stopEventLoop();
    });

    glbase.getWinMan()->startEventLoop();  // blocking
    t.join();
    std::cout << std::endl;

    glbase.stopProcCallbackLoop();
    glbase.destroy();
}

}
