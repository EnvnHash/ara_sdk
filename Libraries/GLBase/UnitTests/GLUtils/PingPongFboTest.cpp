#include "GLBaseUnitTestCommon.h"
#include <Utils/FBO.h>
#include <Utils/PingPongFbo.h>

namespace ara::GLBaseUnitTest::PingPongFboTest {

using PingPongFboTest = GLBaseTest;

constexpr glm::ivec2 kSize{4, 2};

Rgba firstPixel(GLuint texId) {
    std::vector<GLubyte> data(kSize.x * kSize.y * 4);
    glBindTexture(GL_TEXTURE_2D, texId);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    return pixelAt(data, kSize.x, {0, 0});
}

TEST_F(PingPongFboTest, InitAndGetters) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase      glbase;
    PingPongFbo pp(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y, .type = GL_RGBA16F});

    EXPECT_EQ(pp.m_src, pp[0]);
    EXPECT_EQ(pp.m_dst, pp[1]);
    EXPECT_EQ(pp.getWidth(), static_cast<GLuint>(kSize.x));
    EXPECT_EQ(pp.getHeight(), static_cast<GLuint>(kSize.y));
    EXPECT_EQ(pp.getDepth(), 1u);
    EXPECT_EQ(pp.getBitCount(), 64u);
    EXPECT_EQ(pp.getTarget(), static_cast<GLenum>(GL_TEXTURE_2D));
    EXPECT_NE(pp.getSrcTexId(), 0u);
    EXPECT_NE(pp.getDstTexId(), 0u);
    EXPECT_NE(pp.getSrcTexId(), pp.getDstTexId());
    EXPECT_EQ(pp.getSrcTexId(0), pp.getSrcTexId());
    EXPECT_EQ(pp.getDstTexId(1), 0u);

    // both FBOs are cleared to transparent black on construction
    EXPECT_EQ(firstPixel(pp.getSrcTexId()), (Rgba{0, 0, 0, 0}));
    EXPECT_EQ(firstPixel(pp.getDstTexId()), (Rgba{0, 0, 0, 0}));

    // default constructed
    PingPongFbo empty;
    EXPECT_EQ(empty.getWidth(), 0u);
    EXPECT_EQ(empty.getSrcTexId(), 0u);
}

TEST_F(PingPongFboTest, SwapExchangesSrcAndDst) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase      glbase;
    PingPongFbo pp(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});

    const auto srcId = pp.getSrcTexId(), dstId = pp.getDstTexId();
    pp.swap();
    EXPECT_EQ(pp.getSrcTexId(), dstId);
    EXPECT_EQ(pp.getDstTexId(), srcId);
    EXPECT_EQ(pp.m_src, pp[1]);
    pp.swap();
    EXPECT_EQ(pp.getSrcTexId(), srcId);
    EXPECT_EQ(pp.getDstTexId(), dstId);
}

TEST_F(PingPongFboTest, BindRendersIntoDstWhichBecomesSrcAfterSwap) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase      glbase;
    PingPongFbo pp(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});

    // iterate: every pass renders into dst, then swaps. pass i writes color i
    const std::array<glm::vec4, 3> cols{glm::vec4{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}};
    const std::array<Rgba, 3>      pix{kRedPx, kGreenPx, kBluePx};
    for (int i = 0; i < 3; i++) {
        pp.bind();
        GLint bound = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &bound);
        EXPECT_EQ(bound, static_cast<GLint>(pp.m_dst->getFbo()));
        pp.m_dst->clearToColor(cols[i].r, cols[i].g, cols[i].b, cols[i].a);
        pp.unbind();
        pp.swap();
        EXPECT_EQ(firstPixel(pp.getSrcTexId()), pix[i]);
        if (i > 0) {
            EXPECT_EQ(firstPixel(pp.getDstTexId()), pix[i - 1]);
        }
    }
    GLint bound = -1;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &bound);
    EXPECT_EQ(bound, 0);
}

TEST_F(PingPongFboTest, ClearFunctionsAffectBothFbos) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase      glbase;
    PingPongFbo pp(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});

    pp.clearWhite();
    EXPECT_EQ(firstPixel(pp.getSrcTexId()), (Rgba{255, 255, 255, 0}));
    EXPECT_EQ(firstPixel(pp.getDstTexId()), (Rgba{255, 255, 255, 0}));

    pp.clear(0.f);  // alpha = 1 - 0
    EXPECT_EQ(firstPixel(pp.getSrcTexId()), kBlackPx);
    EXPECT_EQ(firstPixel(pp.getDstTexId()), kBlackPx);
}

// BUG: PingPongFbo::clearAlpha() calls clearToColor() on both FBOs without binding them, so it clears whatever
// framebuffer is currently bound instead of the two FBOs
TEST_F(PingPongFboTest, DISABLED_ClearAlphaClearsBothFbos) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase      glbase;
    PingPongFbo pp(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});

    pp.clearAlpha(1.f, 1.f);
    EXPECT_EQ(firstPixel(pp.getSrcTexId()), (Rgba{255, 255, 255, 255}));
    EXPECT_EQ(firstPixel(pp.getDstTexId()), (Rgba{255, 255, 255, 255}));
}

TEST_F(PingPongFboTest, FiltersApplyToBothFbos) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase      glbase;
    PingPongFbo pp(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});
    pp.setMinFilter(GL_NEAREST);
    pp.setMagFilter(GL_NEAREST);
    for (int i = 0; i < 2; i++) {
        EXPECT_EQ(pp[i]->getMinFilterType(), static_cast<GLenum>(GL_NEAREST));
        EXPECT_EQ(pp[i]->getMagFilterType(), static_cast<GLenum>(GL_NEAREST));
        GLint v = 0;
        glBindTexture(GL_TEXTURE_2D, pp[i]->getColorImg());
        glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, &v);
        EXPECT_EQ(v, GL_NEAREST);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

}  // namespace ara::GLBaseUnitTest::PingPongFboTest
