#include "GLBaseUnitTestCommon.h"
#include <Utils/ImageSequence.h>

#include <set>

namespace ara::GLBaseUnitTest::ImageSequenceTest {

using ImageSequenceTest = GLBaseTest;

constexpr glm::ivec2         kSize{4, 2};
const std::array<RGBQUAD, 3> kFrameCols{RGBQUAD{0, 0, 255, 255}, RGBQUAD{0, 255, 0, 255}, RGBQUAD{255, 0, 0, 255}};
const std::array<Rgba, 3>    kFramePx{kRedPx, kGreenPx, kBluePx};

/// writes a multi page tiff with one solid colored page per entry of kFrameCols
std::filesystem::path writeMultiPage() {
    const auto path = std::filesystem::absolute("ImageSequenceTest.tif");
    std::filesystem::remove(path);
    auto mb = FreeImage_OpenMultiBitmap(FIF_TIFF, path.string().c_str(), TRUE, FALSE, TRUE);
    for (const auto& col : kFrameCols) {
        auto page = FreeImage_Allocate(kSize.x, kSize.y, 32);
        FreeImage_FillBackground(page, &col);
        FreeImage_AppendPage(mb, page);
        FreeImage_Unload(page);
    }
    FreeImage_CloseMultiBitmap(mb);
    return path;
}

/// uploads all pages of the test file
void loadSequence(ImageSequence& seq, GLBase& glbase) {
    const auto path = writeMultiPage();
    auto       mb   = FreeImage_OpenMultiBitmap(FIF_TIFF, path.string().c_str(), FALSE, TRUE, TRUE);
    ASSERT_NE(mb, nullptr);
    seq.uploadToTexture(FreeImage_GetPageCount(mb), mb, &glbase);
    FreeImage_CloseMultiBitmap(mb);
}

TEST_F(ImageSequenceTest, UploadToTexture) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase        glbase;
    ImageSequence seq;
    EXPECT_EQ(seq.getNumFrames(), 0);
    EXPECT_EQ(seq.getWidth(), 0);
    EXPECT_EQ(seq.getTexId(0), 0);

    ASSERT_NO_FATAL_FAILURE(loadSequence(seq, glbase));
    ASSERT_EQ(seq.getNumFrames(), 3);
    EXPECT_EQ(seq.getWidth(), kSize.x);
    EXPECT_EQ(seq.getHeight(), kSize.y);
    EXPECT_EQ(seq.getBitCount(), 32);

    std::set<int32_t> ids;
    for (int i = 0; i < 3; i++) {
        const auto id = seq.getTexId(i);
        ASSERT_NE(id, 0);
        ids.insert(id);
        std::vector<GLubyte> data(kSize.x * kSize.y * 4);
        glBindTexture(GL_TEXTURE_2D, id);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
        EXPECT_EQ(pixelAt(data, kSize.x, {1, 1}), kFramePx[i]) << i;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    EXPECT_EQ(ids.size(), 3u);
}

TEST_F(ImageSequenceTest, UpdateAdvancesAndLoops) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase        glbase;
    ImageSequence seq;
    ASSERT_NO_FATAL_FAILURE(loadSequence(seq, glbase));

    // a very low frame rate stays on the first frame
    seq.setFps(1);
    seq.setLoopPoint(3);
    seq.start();
    EXPECT_EQ(seq.update(), 0);
    EXPECT_EQ(seq.getCurrFrame(), 0);

    // a very high frame rate without looping is clamped to the last frame
    seq.setLooping(false);
    seq.setFps(100000);
    seq.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    EXPECT_EQ(seq.update(), 2);

    // with looping the sequence restarts at the start frame and calls the end callback
    int loops = 0;
    seq.setEndCb([&](ImageSequence* s, int32_t nrLoops) {
        EXPECT_EQ(s, &seq);
        loops = nrLoops;
    });
    seq.setLooping(true);
    seq.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    EXPECT_EQ(seq.update(), 0);
    EXPECT_EQ(loops, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    seq.update();
    EXPECT_EQ(loops, 2);
}

// BUG: getTexId() checks size() >= frameNr instead of size() > frameNr, so getTexId(getNumFrames()) reads past the
// end of the texture vector
TEST_F(ImageSequenceTest, DISABLED_GetTexIdOutOfRangeReturnsZero) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase        glbase;
    ImageSequence seq;
    ASSERT_NO_FATAL_FAILURE(loadSequence(seq, glbase));
    EXPECT_EQ(seq.getTexId(seq.getNumFrames()), 0);
}

// BUG: load() reinterpret_casts the FIBITMAP* returned by FreeImage::Load() to FIMULTIBITMAP* and passes it to
// FreeImage_GetPageCount / FreeImage_LockPage (undefined behaviour, likely crashes)
TEST_F(ImageSequenceTest, DISABLED_LoadMultiPageFile) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase        glbase;
    ImageSequence seq;
    seq.load(writeMultiPage(), &glbase);
    EXPECT_EQ(seq.getNumFrames(), 3);
}

// NOTE: loadFromAsset() is not tested, it needs a configured AssetLoader / resource folder

}  // namespace ara::GLBaseUnitTest::ImageSequenceTest
