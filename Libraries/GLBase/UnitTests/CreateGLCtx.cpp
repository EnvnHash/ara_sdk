#include "GLBaseUnitTestCommon.h"

namespace ara::GLBaseUnitTest::CreateGLCtx {

TEST_F(GLBaseTest, CreateGLCtx) {
    const auto ctx = GLBase::createOpenGLCtx(true);
    ASSERT_TRUE(ctx);
    ctx->destroy();
}

}
