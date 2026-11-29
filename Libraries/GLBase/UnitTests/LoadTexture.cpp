#include "GLBaseUnitTestCommon.h"
#include <Utils/Texture.h>
#include <GeoPrimitives/Quad.h>
#include <Utils/Typo/TypoGlyphMap.h>
#include "Asset/AssetManager.h"

using namespace std;
using fs = std::filesystem::path;

namespace ara::GLBaseUnitTest::LoadTexture {
    static GLFWWindow gwin;
    static unique_ptr<Quad> quad;
    static Shaders *texShader;
    static GLBase m_glbase;
    static Texture tex(&m_glbase);
    static glWinPar gp{
        .size = glm::ivec2{ 64, 64 }
    };             // define Parameters for windows instantiating

    static bool didRun = false;

    static void staticDrawFunc() {
        // set some OpenGL parameters
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);              // clear the screen
        glViewport(0, 0, gp.size.x, gp.size.y);        // set the drawable area

        texShader->begin();                             // bind the shader
        texShader->setIdentMatrix4fv("m_pvm");      // set the model-view-projection matrix to an indent matrix
        texShader->setUniform1i("tex", 0);      // set the texture unit we are using
        tex.bind(0);                                   // bind the texture to that unit
        quad->draw();                                   // draw the quad, the quad will be white which is the standard color of a Quad

        vector<GLubyte> data(gp.size.x * gp.size.y * 4);
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, gp.size.x, gp.size.y, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
        ASSERT_EQ(postGLError(), GL_NO_ERROR);          // be sure that there are no GL errors, just for testing, normally not needed

        // Read the rendered back buffer before swapping; the front buffer is not reliable after a swap.
        const int segStep = gp.size.x / 4;
        int segStepHalf = segStep / 2;

        // define colors to expect and their position
        vector<tuple<int, int, glm::ivec3>> checkColors;
        checkColors.emplace_back(segStepHalf, segStepHalf, glm::ivec3(255, 0, 0));
        checkColors.emplace_back(segStep + segStepHalf, segStepHalf, glm::ivec3(0, 255, 0));
        checkColors.emplace_back(segStep * 2 + segStepHalf, segStepHalf, glm::ivec3(0, 0, 255));
        checkColors.emplace_back(segStep * 3 + segStepHalf, segStepHalf, glm::ivec3(0, 255, 255));

        checkColors.emplace_back(segStepHalf, segStep + segStepHalf, glm::ivec3(0, 0, 255));
        checkColors.emplace_back(segStep + segStepHalf, segStep + segStepHalf, glm::ivec3(0, 255, 255));
        checkColors.emplace_back(segStep * 2 + segStepHalf, segStep + segStepHalf, glm::ivec3(255, 0, 255));
        checkColors.emplace_back(segStep * 3 + segStepHalf, segStep + segStepHalf, glm::ivec3(255, 255, 0));

        checkColors.emplace_back(segStepHalf, segStep * 2 + segStepHalf, glm::ivec3(255, 0, 255));
        checkColors.emplace_back(segStep + segStepHalf, segStep * 2 + segStepHalf, glm::ivec3(255, 255, 0));
        checkColors.emplace_back(segStep * 2 + segStepHalf, segStep * 2 + segStepHalf, glm::ivec3(255, 0, 0));
        checkColors.emplace_back(segStep * 3 + segStepHalf, segStep * 2 + segStepHalf, glm::ivec3(0, 255, 0));

        checkColors.emplace_back(segStepHalf, segStep * 3 + segStepHalf, glm::ivec3(255, 0, 0));
        checkColors.emplace_back(segStep + segStepHalf, segStep * 3 + segStepHalf, glm::ivec3(0, 255, 0));
        checkColors.emplace_back(segStep * 2 + segStepHalf, segStep * 3 + segStepHalf, glm::ivec3(0, 0, 255));
        checkColors.emplace_back(segStep * 3 + segStepHalf, segStep * 3 + segStepHalf, glm::ivec3(0, 255, 255));

        for (auto &it: checkColors) {
            const size_t ptr = (std::get<0>(it) + std::get<1>(it) * gp.size.x) * 4;
            for (int i = 0; i < 3; i++) {
                EXPECT_EQ(static_cast<int>(data[ptr + i]), std::get<2>(it)[i]);
            }
        }

        gwin.swap();
        didRun = true;
        gwin.destroy();
    }

    TEST(GLBaseTest, LoadTexture) {
        ASSERT_TRUE(gwin.create(gp));
        ASSERT_EQ(true, initGLEW());

        quad = make_unique<Quad>(QuadInitParams{.color = { 1.f, 0.f, 0.f, 1.f} });  // create a Quad, standard width and height (normalized into -1|1), static red
        texShader = m_glbase.shaderCollector().getStdTex(); // get a simple standard color shader
        const auto texturePath = fs(__FILE__).parent_path() / "data" / "loadTexTest.png";
        ASSERT_NE(tex.loadTexture2D(texturePath.string(), 1), 0U);
        staticDrawFunc();

        EXPECT_TRUE(didRun);
    }
}

