//
// Created by sven on 30-10-26.
//

#include "GLBaseUnitTestCommon.h"
#include <Utils/FBO.h>

namespace ara::GLBaseUnitTest::Fbo {

TEST_F(GLBaseTest, FboSaveToFile) {
    const std::string fileName = "FboSaveFileTest.png";
    constexpr glm::ivec2 size{4, 4};

    ASSERT_NO_FATAL_FAILURE(createWindow(size));
    {
        GLBase glbase;
        Texture tex(&glbase);
        tex.allocate2D(size.x, size.y, GL_RGBA8, GL_RGBA, GL_TEXTURE_2D, GL_UNSIGNED_BYTE, 1, 0);

        FBO fbo;
        fbo.setGlbase(&glbase);
        fbo.fromTex(tex.getId(), size.x, size.y, GL_RGBA8, 1, GL_LINEAR, GL_LINEAR);
        ASSERT_TRUE(fbo.saveToFile(fileName, 0, GL_RGBA8));
    }

    // the freshly allocated texture is expected to be all zero
    compareBitmapToFile(std::vector<GLubyte>(size.x * size.y * 4, 0), fileName, size.x, size.y, 0);
}

}
