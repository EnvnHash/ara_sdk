#include "GLBaseUnitTestCommon.h"
#include <Utils/FBO.h>

namespace ara::GLBaseUnitTest::CreateFbo {

TEST_F(GLBaseTest, CreateFbo) {
    GLBase glbase;
    ASSERT_TRUE(glbase.init(false));
    glbase.makeCurrent();

    for (int i = 0; i < 40; i++) {
        FBO fbo(FboInitParams{.glbase = &glbase, .width = 3840, .height = 2160, .wrapMode = GL_CLAMP_TO_EDGE});
        EXPECT_EQ(postGLError(), GL_NO_ERROR);
        glFinish();
    }
}

}
