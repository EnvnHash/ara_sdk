#include "GLBaseUnitTestCommon.h"
#include <Utils/PBO.h>

namespace ara::GLBaseUnitTest::PBOTest {

using PBOTest = GLBaseTest;

constexpr glm::ivec2 kSize{4, 4};
constexpr size_t     kBytes = kSize.x * kSize.y * 4;

/// downloads in BGRA, which is the external format the PBO uses for GL_RGBA8
std::vector<GLubyte> downloadTex(GLuint id) {
    std::vector<GLubyte> data(kBytes);
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, data.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    return data;
}

std::vector<GLubyte> pattern(int seed) {
    std::vector<GLubyte> d(kBytes);
    for (size_t i = 0; i < d.size(); i++) {
        d[i] = static_cast<GLubyte>(i * 7 + seed);
    }
    return d;
}

/// the PBO uploads asynchronously: the data passed to upload() reaches the texture with the next upload() call
void checkLatency(PBO& pbo, Texture& tex) {
    const auto a = pattern(1), b = pattern(100);
    pbo.upload(tex.getId(), a.data());
    pbo.upload(tex.getId(), b.data());
    EXPECT_TRUE(downloadTex(tex.getId()) == a);
    pbo.upload(tex.getId(), b.data());
    EXPECT_TRUE(downloadTex(tex.getId()) == b);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(PBOTest, UploadReachesTextureWithOneFrameLatency) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase  glbase;
    Texture tex(&glbase);
    tex.allocate2D(kSize.x, kSize.y, GL_RGBA8, GL_RGBA, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);

    PBO pbo(kSize.x, kSize.y, GL_RGBA8);
    EXPECT_TRUE(pbo.isInited());
    checkLatency(pbo, tex);
}

TEST_F(PBOTest, DefaultConstructedWithSetters) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase  glbase;
    Texture tex(&glbase);
    tex.allocate2D(kSize.x, kSize.y, GL_RGBA8, GL_RGBA, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);

    PBO pbo;
    EXPECT_FALSE(pbo.isInited());
    pbo.setSize(kSize.x, kSize.y);
    pbo.setFormat(GL_RGBA8);
    pbo.init();
    EXPECT_TRUE(pbo.isInited());
    checkLatency(pbo, tex);
}

TEST_F(PBOTest, ResizePboArray) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase  glbase;
    Texture tex(&glbase);
    tex.allocate2D(kSize.x, kSize.y, GL_RGBA8, GL_RGBA, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);

    for (int nrBufs : {2, 4}) {
        SCOPED_TRACE(nrBufs);
        PBO pbo(kSize.x, kSize.y, GL_RGBA8);
        pbo.resizePBOArray(nrBufs);
        EXPECT_TRUE(pbo.isInited());
        checkLatency(pbo, tex);
    }
}

TEST_F(PBOTest, ResizeToSmallerSize) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase  glbase;
    Texture tex(&glbase);
    tex.allocate2D(4, 1, GL_R8, GL_RED, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);  // 4 byte rows, no unpack padding

    PBO pbo(kSize.x, kSize.y, GL_RGBA8);
    pbo.resize(4, 1, GL_R8);
    const std::array<GLubyte, 4> data{10, 20, 30, 40};
    pbo.upload(tex.getId(), data.data());
    pbo.upload(tex.getId(), data.data());

    std::array<GLubyte, 4> res{};
    glBindTexture(GL_TEXTURE_2D, tex.getId());
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RED, GL_UNSIGNED_BYTE, res.data());
    EXPECT_EQ(res, data);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

}  // namespace ara::GLBaseUnitTest::PBOTest
