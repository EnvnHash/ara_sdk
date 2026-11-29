#include <GLBaseUnitTestCommon.h>
#include <WindowManagement/GLFWWindow.h>
#include <Shaders/ShaderCollector.h>
#include <GeoPrimitives/Quad.h>

using namespace std;

namespace ara::GLBaseUnitTest::ThreadedWindow {
    TEST(GLBaseTest, ThreadedWindow) {
        // init glfw
        ASSERT_TRUE(glfwInit());

        constexpr int nrThreads = 4;
        vector<thread> threads;
        auto windows = vector<GLFWWindow>(nrThreads);
        vector<GLubyte> pixelData(nrThreads * 4);
        vector<GLenum> glErrors(nrThreads, GL_NO_ERROR);
        createThreads(nrThreads, windows);

        // make no context current
        glfwMakeContextCurrent(nullptr);

        // create drawing threads for each windows
        for (int i = 0; i < nrThreads; i++)
            threads.emplace_back([&windows, &pixelData, &glErrors, i]() {

                windows[i].makeCurrent();

                {
                    ShaderCollector shCol;  // create a ShaderCollector
                    unique_ptr<Quad> quad;
                    Shaders *colShader;

                    quad = make_unique<Quad>(QuadInitParams{.color = { 1.f, 0.f, 0.f, 1.f} });  // create a Quad, standard width and height (normalized into -1|1), static red
                    colShader = shCol.getStdCol(); // get a simple standard color shader

                    // set some OpenGL parameters
                    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);                    // clear the screen
                    glViewport(0, 0, (GLsizei) windows[i].getWidth(), (GLsizei) windows[i].getHeight());    // set the drawable arean

                    colShader->begin();                     // bind the shader
                    colShader->setIdentMatrix4fv("m_pvm");  // set the model-view-projection matrix to an indent matrix
                    quad->draw();                           // draw the quad, the quad will be white which is the standard color of a Quad

                    glReadBuffer(GL_BACK);
                    glPixelStorei(GL_PACK_ALIGNMENT, 1);
                    glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixelData.data() + i * 4);
                    glErrors[i] = postGLError();

                    windows[i].swap();                        // execute the opengl command queue by swapping the framebuffers, runLoop() does this automatically so we want to quit immediately so we do the swap manually here
                }

                glfwMakeContextCurrent(nullptr);

            });

        for (int i = 0; i < nrThreads; i++) {
            threads[i].join();
            const auto offset = static_cast<size_t>(i) * 4;
            EXPECT_EQ(glErrors[i], GL_NO_ERROR);
            EXPECT_EQ(pixelData[offset], 255);
            EXPECT_EQ(pixelData[offset + 1], 0);
            EXPECT_EQ(pixelData[offset + 2], 0);
            EXPECT_EQ(pixelData[offset + 3], 255);
            windows[i].destroy(false);
        }

        glfwTerminate();
    }
}

