#include "GLBaseUnitTestCommon.h"
#include <Utils/TextureData.h>

namespace ara::GLBaseUnitTest::TextureDataTest {

// TextureData is a plain data holder, check its defaults
TEST(TextureDataTest, Defaults) {
    const TextureData td;
    EXPECT_EQ(td.pBitmap, nullptr);
    EXPECT_EQ(td.textureID, 0u);
    EXPECT_EQ(td.target, static_cast<GLenum>(GL_TEXTURE_2D));
    EXPECT_EQ(td.internalFormat, static_cast<GLenum>(GL_RGB));
    EXPECT_EQ(td.format, static_cast<GLenum>(GL_RGB));
    EXPECT_EQ(td.pixelType, static_cast<GLenum>(GL_UNSIGNED_BYTE));
    EXPECT_EQ(td.bits, nullptr);
    EXPECT_EQ(td.width, 0u);
    EXPECT_EQ(td.height, 0u);
    EXPECT_EQ(td.depth, 0u);
    EXPECT_EQ(td.nrChan, 3u);
    EXPECT_EQ(td.samples, 1u);
    EXPECT_FALSE(td.bAllocated);
    for (const auto* face : td.faceData) {
        EXPECT_EQ(face, nullptr);
    }
}

}  // namespace ara::GLBaseUnitTest::TextureDataTest
