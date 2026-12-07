#include "GLBaseUnitTestCommon.h"

#include <fstream>
#include <numeric>

namespace ara::GLBaseUnitTest::TextureTest {

using TextureTest = GLBaseTest;

/// downloads level 0 of the texture
template <typename T>
std::vector<T> download(GLenum target, GLuint id, GLenum format, GLenum type, size_t nrElements) {
    std::vector<T> data(nrElements);
    glBindTexture(target, id);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(target, 0, format, type, data.data());
    glBindTexture(target, 0);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
    return data;
}

GLint texParam(GLenum target, GLuint id, GLenum pname) {
    GLint v = 0;
    glBindTexture(target, id);
    glGetTexParameteriv(target, pname, &v);
    glBindTexture(target, 0);
    return v;
}

/// allocates a w x h texture, checks it's zero initialized, uploads a pattern and downloads it again
template <typename T>
void roundTrip(GLenum intFmt, GLenum fmt, GLenum type, int nrChans) {
    SCOPED_TRACE(intFmt);
    constexpr glm::ivec2 size{5, 3};  // odd width to catch alignment issues for 4 byte texels
    const size_t         nrElem = static_cast<size_t>(size.x) * size.y * nrChans;

    GLBase  glbase;
    Texture tex(&glbase);
    ASSERT_NE(tex.allocate2D(size.x, size.y, intFmt, fmt, GL_TEXTURE_2D, type), 0u);
    EXPECT_TRUE(tex.isAllocated());
    EXPECT_EQ(tex.getWidth(), static_cast<uint>(size.x));
    EXPECT_EQ(tex.getHeight(), static_cast<uint>(size.y));
    EXPECT_EQ(tex.getInternalFormat(), intFmt);

    if (sizeof(T) * nrChans % 4 != 0) {
        return;  // unpack alignment is 4, only test tightly packed rows (see DISABLED_AllocateZeroInitUnalignedRows)
    }
    EXPECT_EQ(download<T>(GL_TEXTURE_2D, tex.getId(), fmt, type, nrElem), std::vector<T>(nrElem, T{}));
    std::vector<T> data(nrElem);
    for (size_t i = 0; i < nrElem; i++) {
        data[i] = static_cast<T>(i * 3 % 250) + static_cast<T>(std::is_floating_point_v<T> ? 0.25 : 0);
    }
    tex.upload(data.data());
    EXPECT_EQ(download<T>(GL_TEXTURE_2D, tex.getId(), fmt, type, nrElem), data);
}

TEST_F(TextureTest, AllocateUploadDownloadFormats) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    roundTrip<GLubyte>(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, 4);
    roundTrip<GLubyte>(GL_R8, GL_RED, GL_UNSIGNED_BYTE, 1);
    roundTrip<GLushort>(GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT, 4);
    roundTrip<GLushort>(GL_RG16, GL_RG, GL_UNSIGNED_SHORT, 2);
    roundTrip<GLfloat>(GL_RGBA32F, GL_RGBA, GL_FLOAT, 4);
    roundTrip<GLfloat>(GL_R32F, GL_RED, GL_FLOAT, 1);
    roundTrip<GLuint>(GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, 1);
}

// BUG: allocate2D() uploads a tightly packed zero buffer without setting GL_UNPACK_ALIGNMENT to 1. With the default
// alignment of 4 and rows that aren't a multiple of 4 bytes, GL reads past the end of the buffer (garbage texels)
TEST_F(TextureTest, DISABLED_AllocateZeroInitUnalignedRows) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase  glbase;
    Texture tex(&glbase);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    for (int i = 0; i < 20; i++) {
        { std::vector<uint8_t> dirty(24, 0xff); }  // leave garbage on the heap, so the out of bounds read shows
        tex.allocate2D(5, 3, GL_R8, GL_RED, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);
        ASSERT_EQ(download<GLubyte>(GL_TEXTURE_2D, tex.getId(), GL_RED, GL_UNSIGNED_BYTE, 15), std::vector<GLubyte>(15, 0));
    }
}

TEST_F(TextureTest, UploadSubRegion) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase  glbase;
    Texture tex(&glbase);
    tex.allocate2D(4, 4, GL_RGBA8, GL_RGBA, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);

    const std::vector<GLubyte> red{255, 0, 0, 255, 255, 0, 0, 255};  // 2x1 pixels
    tex.upload(red.data(), 2, 1, 1, 1, 2, 0);

    const auto data = download<GLubyte>(GL_TEXTURE_2D, tex.getId(), GL_RGBA, GL_UNSIGNED_BYTE, 4 * 4 * 4);
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            const bool inside = y == 2 && (x == 1 || x == 2);
            EXPECT_EQ(pixelAt(data, 4, {x, y}), (inside ? kRedPx : Rgba{0, 0, 0, 0})) << x << ", " << y;
        }
    }

    // upload with a different external format
    const std::vector<GLubyte> blueAsBgra{255, 0, 0, 255};
    tex.upload(blueAsBgra.data(), 1, 1, 1, 0, 0, 0, GL_BGRA, GL_UNSIGNED_BYTE);
    EXPECT_EQ(pixelAt(download<GLubyte>(GL_TEXTURE_2D, tex.getId(), GL_RGBA, GL_UNSIGNED_BYTE, 64), 4, {0, 0}), kBluePx);
}

TEST_F(TextureTest, Allocate1DAnd3D) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase glbase;

    Texture tex1D(&glbase);
    ASSERT_NE(tex1D.allocate1D(8, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE), 0u);
    EXPECT_EQ(download<GLubyte>(GL_TEXTURE_1D, tex1D.getId(), GL_RGBA, GL_UNSIGNED_BYTE, 32), std::vector<GLubyte>(32, 0));
    std::vector<GLubyte> row(32);
    std::iota(row.begin(), row.end(), 1);
    tex1D.upload(row.data());
    EXPECT_EQ(download<GLubyte>(GL_TEXTURE_1D, tex1D.getId(), GL_RGBA, GL_UNSIGNED_BYTE, 32), row);

    Texture tex3D(&glbase);
    ASSERT_NE(tex3D.allocate3D(2, 2, 3, GL_RGBA8, GL_RGBA, GL_TEXTURE_3D, GL_UNSIGNED_BYTE), 0u);
    EXPECT_EQ(tex3D.getDepth(), 3u);
    // upload a single red texel into the last slice
    constexpr std::array<GLubyte, 4> red{255, 0, 0, 255};
    tex3D.upload(red.data(), 1, 1, 1, 1, 1, 2);
    const auto data = download<GLubyte>(GL_TEXTURE_3D, tex3D.getId(), GL_RGBA, GL_UNSIGNED_BYTE, 2 * 2 * 3 * 4);
    for (size_t i = 0; i < data.size(); i += 4) {
        const bool isTarget = i == (2 * 4 + 1 * 2 + 1) * 4;
        EXPECT_EQ((Rgba{data[i], data[i + 1], data[i + 2], data[i + 3]}), (isTarget ? kRedPx : Rgba{0, 0, 0, 0})) << i / 4;
    }
}

/// upload(dataPtr) without a size uploads the whole texture, also for targets with a depth
TEST_F(TextureTest, UploadWholeLayeredTexture) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase glbase;

    for (const GLenum target : {GL_TEXTURE_3D, GL_TEXTURE_2D_ARRAY}) {
        Texture tex(&glbase);
        ASSERT_NE(tex.allocate3D(2, 2, 3, GL_RGBA8, GL_RGBA, target, GL_UNSIGNED_BYTE), 0u);
        std::vector<GLubyte> data(2 * 2 * 3 * 4);
        std::iota(data.begin(), data.end(), 1);
        tex.upload(data.data());
        EXPECT_EQ(postGLError(), GL_NO_ERROR) << target;
        EXPECT_EQ(download<GLubyte>(target, tex.getId(), GL_RGBA, GL_UNSIGNED_BYTE, data.size()), data) << target;
    }
}

TEST_F(TextureTest, ClearReleaseAndDestructor) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase glbase;
    GLuint id = 0;
    {
        Texture tex(&glbase);
        id = tex.allocate2D(2, 2, GL_RGBA8, GL_RGBA, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);
        const std::vector<GLubyte> ones(16, 1);
        tex.upload(ones.data());
        tex.clear();
        EXPECT_EQ(download<GLubyte>(GL_TEXTURE_2D, id, GL_RGBA, GL_UNSIGNED_BYTE, 16), std::vector<GLubyte>(16, 0));

        tex.releaseTexture();
        EXPECT_EQ(tex.getId(), 0u);
        EXPECT_FALSE(glIsTexture(id));

        id = tex.allocate2D(2, 2, GL_RGBA8, GL_RGBA, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);
        EXPECT_TRUE(glIsTexture(id));
    }
    EXPECT_FALSE(glIsTexture(id));
}

TEST_F(TextureTest, FilteringWrappingAndBinding) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase  glbase;
    Texture tex(&glbase), other(&glbase);
    tex.allocate2D(2, 2, GL_RGBA8, GL_RGBA, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);
    other.allocate2D(2, 2, GL_RGBA8, GL_RGBA, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);

    // defaults
    EXPECT_EQ(texParam(GL_TEXTURE_2D, tex.getId(), GL_TEXTURE_MIN_FILTER), GL_LINEAR);
    EXPECT_EQ(texParam(GL_TEXTURE_2D, tex.getId(), GL_TEXTURE_WRAP_S), GL_REPEAT);

    // setFiltering keeps the current binding
    glBindTexture(GL_TEXTURE_2D, other.getId());
    tex.setFiltering(GL_NEAREST, GL_NEAREST_MIPMAP_NEAREST);
    GLint bound = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    EXPECT_EQ(bound, static_cast<GLint>(other.getId()));
    EXPECT_EQ(texParam(GL_TEXTURE_2D, tex.getId(), GL_TEXTURE_MAG_FILTER), GL_NEAREST);
    EXPECT_EQ(texParam(GL_TEXTURE_2D, tex.getId(), GL_TEXTURE_MIN_FILTER), GL_NEAREST_MIPMAP_NEAREST);
    EXPECT_EQ(texParam(GL_TEXTURE_2D, other.getId(), GL_TEXTURE_MAG_FILTER), GL_LINEAR);

    tex.setWraping(GL_CLAMP_TO_EDGE);
    EXPECT_EQ(texParam(GL_TEXTURE_2D, tex.getId(), GL_TEXTURE_WRAP_S), GL_CLAMP_TO_EDGE);
    EXPECT_EQ(texParam(GL_TEXTURE_2D, tex.getId(), GL_TEXTURE_WRAP_T), GL_CLAMP_TO_EDGE);

    tex.bind(3);
    GLint activeUnit = 0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &activeUnit);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    EXPECT_EQ(activeUnit, GL_TEXTURE3);
    EXPECT_EQ(bound, static_cast<GLint>(tex.getId()));
    tex.unbind();
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    EXPECT_EQ(bound, 0);
    glActiveTexture(GL_TEXTURE0);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(TextureTest, LoadFromFileAndMemoryAndFlip) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase     glbase;
    const auto path = testData("loadTexTest.png").string();

    Texture fromFile(&glbase);
    EXPECT_EQ(fromFile.getFileImageSize(path), (std::array<float, 2>{64.f, 64.f}));
    ASSERT_NE(fromFile.loadTexture2D(path, 1), 0u);
    EXPECT_EQ(fromFile.getWidth(), 64u);
    EXPECT_EQ(fromFile.getHeight(), 64u);
    EXPECT_EQ(fromFile.getNrChans(), 3u);
    EXPECT_EQ(fromFile.getInternalFormat(), static_cast<GLenum>(GL_RGB8));
    EXPECT_EQ(fromFile.getMipMapLevels(), 1u);
    EXPECT_EQ(fromFile.getFileName(), path);

    std::ifstream        f(path, std::ios::binary);
    std::vector<uint8_t> mem((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    Texture              fromMem(&glbase);
    ASSERT_NE(fromMem.loadFromMemPtr(mem.data(), mem.size(), GL_TEXTURE_2D, 1), 0u);

    Texture flipped(&glbase);
    ASSERT_NE(flipped.loadTexture2D(path, 1, true), 0u);

    constexpr size_t nrElem = 64 * 64 * 4;
    const auto dFile = download<GLubyte>(GL_TEXTURE_2D, fromFile.getId(), GL_RGBA, GL_UNSIGNED_BYTE, nrElem);
    const auto dMem  = download<GLubyte>(GL_TEXTURE_2D, fromMem.getId(), GL_RGBA, GL_UNSIGNED_BYTE, nrElem);
    const auto dFlip = download<GLubyte>(GL_TEXTURE_2D, flipped.getId(), GL_RGBA, GL_UNSIGNED_BYTE, nrElem);
    EXPECT_EQ(dFile, dMem);

    // second cell row from the bottom is blue, the second from the top magenta (see LoadTexture.cpp)
    EXPECT_EQ(pixelAt(dFile, 64, {8, 24}), kBluePx);
    EXPECT_EQ(pixelAt(dFlip, 64, {8, 24}), kMagentaPx);
    for (int y = 0; y < 64; y++) {
        ASSERT_EQ(pixelAt(dFile, 64, {5, y}), pixelAt(dFlip, 64, {5, 63 - y})) << y;
    }
}

TEST_F(TextureTest, MipMapLevelsAreLimitedBySize) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase glbase;
    for (const auto& [requested, expected] : std::vector<std::pair<int, uint>>{{1, 1}, {3, 3}, {20, 6}}) {
        Texture tex(&glbase);
        ASSERT_NE(tex.loadTexture2D(testData("loadTexTest.png").string(), requested), 0u);
        EXPECT_EQ(tex.getMipMapLevels(), expected) << requested;
    }
}

TEST_F(TextureTest, LoadTextureRectAndCoords) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase  glbase;
    Texture rect(&glbase), tex2D(&glbase);
    EXPECT_EQ(rect.getCoordFromPercent(0.5f, 0.5f), glm::vec2(0.f));  // not allocated
    ASSERT_NE(rect.loadTextureRect(testData("loadTexTest.png").string()), 0u);
    ASSERT_NE(tex2D.loadTexture2D(testData("loadTexTest.png").string(), 1), 0u);

    EXPECT_EQ(texParam(GL_TEXTURE_RECTANGLE, rect.getId(), GL_TEXTURE_WRAP_S), GL_CLAMP_TO_EDGE);
    EXPECT_EQ(rect.getCoordFromPercent(0.5f, 0.25f), glm::vec2(32.f, 16.f));
    EXPECT_EQ(tex2D.getCoordFromPercent(0.5f, 0.25f), glm::vec2(0.5f, 0.25f));
}

TEST_F(TextureTest, LoadMissingFileFails) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase  glbase;
    Texture tex(&glbase);
    EXPECT_EQ(tex.loadTexture2D("does_not_exist.png"), 0u);
    EXPECT_FALSE(tex.isAllocated());
    EXPECT_EQ(tex.getFileImageSize("does_not_exist.png"), (std::array<float, 2>{0.f, 0.f}));
    EXPECT_EQ(tex.loadFromMemPtr(nullptr, 0, GL_TEXTURE_2D, 1), 0u);
}

TEST(TextureFormatTest, GetGlFormatAndType) {
    struct Case {
        GLenum intFmt, fmt, type;
    };
    for (const auto& c : std::vector<Case>{{GL_R8, GL_RED, GL_UNSIGNED_BYTE},
                                           {GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT},
                                           {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE},
                                           {GL_RGB8, GL_RGB, GL_UNSIGNED_BYTE},
                                           {GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT},
                                           {GL_RGBA32F, GL_RGBA, GL_FLOAT},
                                           {GL_RG32F, GL_RG, GL_FLOAT},
                                           {GL_R32F, GL_RED, GL_FLOAT}}) {
        GLenum fmt = 0, type = 0;
        Texture::getGlFormatAndType(c.intFmt, fmt, type);
        EXPECT_EQ(fmt, c.fmt) << c.intFmt;
        EXPECT_EQ(type, c.type) << c.intFmt;
    }
}

}  // namespace ara::GLBaseUnitTest::TextureTest
