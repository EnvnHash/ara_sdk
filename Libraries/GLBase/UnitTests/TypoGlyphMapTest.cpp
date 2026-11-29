#include "GLBaseUnitTestCommon.h"
#include <GeoPrimitives/Quad.h>
#include <Utils/FBO.h>
#include <Utils/Texture.h>
#include <Utils/Typo/TypoGlyphMap.h>
#include "Asset/AssetManager.h"
#include <chrono>

using namespace std;
using namespace glm;
using namespace std::chrono;

namespace ara::GLBaseUnitTest::TypoGlyphMapTest {
    static GLFWWindow gwin;           // create an instance, this will do nothing
    static glWinPar gp;             // define Parameters for windows instantiating
    static bool didRun = false;
    static std::unique_ptr<TypoGlyphMap> typo;
    static GLBase glbase;
    static Texture m_texture(&glbase);
    static ShaderCollector shCol;  // create a ShaderCollector
    static vec4 white(1.f, 1.f, 1.f, 1.f);
    static FIBITMAP *pBitmap;

    static bool staticDrawFunc(double, double, int) {
        didRun = true;

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);       // clear the screen
        glViewport(0, 0, gp.size.x, gp.size.y); // set the drawable arean
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        std::string str = "Hello World";
        typo->print(0, 25, str, 45, &white[0]);

        std::vector<GLubyte> data(static_cast<size_t>(gp.size.x) * static_cast<size_t>(gp.size.y) * 4);
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, gp.size.x, gp.size.y, GL_RGBA, GL_UNSIGNED_BYTE, data.data());

        EXPECT_EQ(postGLError(),
                  GL_NO_ERROR);    // be sure that there are no GL errors, just for testing, normally not needed

        gwin.swap();

        // compare generated and reference image pixel by pixel
        auto texData = &data[0];
        auto refTex = FreeImage_GetBits(pBitmap);

        for (int y = 0; y < gp.size.y; y++) {
            for (int x = 0; x < gp.size.x; x++) {
                for (int i = 0; i < 3; i++)
                    EXPECT_EQ(*(refTex++), *(texData++));

                ++texData;
                ++refTex;
            }
        }

        shCol.clear();
        gwin.close();
        return false;
    }

    TEST(GLBaseTest, TypoGlyphMapTest) {
        didRun = false;

        // direct window creation
        gp.size.x = 168;        // set the windows width
        gp.size.y = 25;       // set the windows height
        gp.shift.x = 100;        // x offset relative to OS screen canvas
        gp.shift.y = 100;        // y offset relative to OS screen canvas

        ASSERT_TRUE(gwin.init(gp));    // now pass the arguments and create the window
        ASSERT_EQ(true, initGLEW());

        const auto dataPath = filesystem::path(__FILE__).parent_path() / "data";
        if (pBitmap) {
            FreeImage::Unload(pBitmap);
            pBitmap = nullptr;
        }
        pBitmap = FreeImage::Load((dataPath / "typoGlyphTest.png").string(), nullptr);
        ASSERT_TRUE(pBitmap);

        typo.reset();
        typo = make_unique<TypoGlyphMap>(gp.size.x, gp.size.y);
        const auto fontPath = (dataPath / "OpenSans-Light.ttf").string();
        typo->loadFont(fontPath.c_str(), &shCol);
        gwin.swap();

        // start a draw loop
        gwin.runLoop(staticDrawFunc);

        EXPECT_TRUE(didRun);
        FreeImage::Unload(pBitmap);
        pBitmap = nullptr;
    }
}