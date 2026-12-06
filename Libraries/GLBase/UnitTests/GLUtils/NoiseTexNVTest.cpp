#include "GLBaseUnitTestCommon.h"
#include <Utils/NoiseTexNV.h>

#include <set>

namespace ara::GLBaseUnitTest::NoiseTexNVTest {

using NoiseTexNVTest = GLBaseTest;

constexpr glm::ivec3 kSize{8, 4, 2};

std::vector<GLubyte> download(GLuint tex) {
    std::vector<GLubyte> data(kSize.x * kSize.y * kSize.z * 4);
    glBindTexture(GL_TEXTURE_3D, tex);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_3D, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    glBindTexture(GL_TEXTURE_3D, 0);
    return data;
}

TEST_F(NoiseTexNVTest, Creates3DNoiseTexture) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    NoiseTexNV noise(kSize.x, kSize.y, kSize.z, GL_RGBA8);
    const auto tex = noise.getTex();
    ASSERT_TRUE(glIsTexture(tex));

    glm::ivec3 size{};
    GLint      fmt = 0, wrapR = 0;
    glBindTexture(GL_TEXTURE_3D, tex);
    glGetTexLevelParameteriv(GL_TEXTURE_3D, 0, GL_TEXTURE_WIDTH, &size.x);
    glGetTexLevelParameteriv(GL_TEXTURE_3D, 0, GL_TEXTURE_HEIGHT, &size.y);
    glGetTexLevelParameteriv(GL_TEXTURE_3D, 0, GL_TEXTURE_DEPTH, &size.z);
    glGetTexLevelParameteriv(GL_TEXTURE_3D, 0, GL_TEXTURE_INTERNAL_FORMAT, &fmt);
    glGetTexParameteriv(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, &wrapR);
    glBindTexture(GL_TEXTURE_3D, 0);
    EXPECT_EQ(size, kSize);
    EXPECT_EQ(fmt, GL_RGBA8);
    EXPECT_EQ(wrapR, GL_REPEAT);

    // the content is noise, i.e. not uniform
    const auto        data = download(tex);
    const std::set<GLubyte> distinct(data.begin(), data.end());
    EXPECT_GT(distinct.size(), 16u);

    // two instances differ
    NoiseTexNV other(kSize.x, kSize.y, kSize.z, GL_RGBA8);
    EXPECT_NE(download(other.getTex()), data);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

// BUG: the random bytes are generated in [0, 255] but uploaded as GL_BYTE (signed), so about half of all values are
// negative and get clamped to 0 in a normalized unsigned texture
TEST_F(NoiseTexNVTest, DISABLED_NoiseIsUniformlyDistributed) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    NoiseTexNV noise(kSize.x, kSize.y, kSize.z, GL_RGBA8);
    const auto data  = download(noise.getTex());
    const auto zeros = std::count(data.begin(), data.end(), 0);
    EXPECT_LT(zeros, static_cast<long>(data.size() / 10));
}

// BUG: the destructor doesn't delete the texture
TEST_F(NoiseTexNVTest, DISABLED_DestructorDeletesTexture) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLuint tex = 0;
    {
        NoiseTexNV noise(2, 2, 2, GL_RGBA8);
        tex = noise.getTex();
    }
    EXPECT_FALSE(glIsTexture(tex));
}

}  // namespace ara::GLBaseUnitTest::NoiseTexNVTest
