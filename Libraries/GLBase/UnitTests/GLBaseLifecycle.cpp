#include "GLBaseUnitTestCommon.h"

// start/stop and create/destroy GLBase repeatedly - there should be no timeouts, deadlocks or memory leaks

namespace ara::GLBaseUnitTest::GLBaseLifecycle {

/// starts the GL callback loop, draws a quad on it, and stops the loop again. iteration is used as a timing variation
static void runCallbackLoopOnce(GLBase& glbase, int iteration) {
    glbase.startGlCallbackProcLoop();  // blocks until the loop is really running

    glbase.addGlCbSync([&] {
        const auto quad = makeQuad();
        beginFrame({50, 50});
        drawQuad(*quad, glbase.shaderCollector().getStdCol());
        std::this_thread::sleep_for(std::chrono::microseconds(iteration));
        EXPECT_EQ(postGLError(), GL_NO_ERROR);
        return true;
    });

    glbase.stopProcCallbackLoop();  // blocks until the loop is really finished
}

/// a new GLBase per iteration
static void runCreationDestruction(int nrIterations, bool initResources, bool alwaysTerminate) {
    for (int i = 0; i < nrIterations; i++) {
        GLBase glbase;
        ASSERT_TRUE(glbase.init(initResources));
        runCallbackLoopOnce(glbase, i);
        glbase.destroy(alwaysTerminate || i == nrIterations - 1);
        std::cout << "." << std::flush;
    }
    std::cout << std::endl;
}

TEST_F(GLBaseTest, GLBaseCreationDestruction) {
    runCreationDestruction(30, false, false);
}

TEST_F(GLBaseTest, GLBaseStopStartResources) {
    runCreationDestruction(50, true, true);
}

TEST_F(GLBaseTest, GLBaseStopStart) {
    GLBase glbase;
    ASSERT_TRUE(glbase.init(false));
    for (int i = 0; i < 50; i++) {
        runCallbackLoopOnce(glbase, i);
        std::cout << "." << std::flush;
    }
    std::cout << std::endl;
    glbase.destroy(true);
}

}
