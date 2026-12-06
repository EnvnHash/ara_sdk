//
// Created by sven on 01-07-25.
//

#include "GLBaseUnitTestCommon.h"

#include <ImageIO/FreeImageHandler.h>
#include "FreeImageTestBitmap.h"

namespace ara::GLBaseUnitTest::FreeImageTest {

/// checks a bitmap loaded from freeimage_test_img.png against the reference data
static void checkBitmap(const BitmapPtr& bitmap) {
    ASSERT_TRUE(bitmap);
    const auto sz = FreeImage::GetSizeFromBitmap(bitmap.get());
    ASSERT_EQ(sz[0], 32u);
    ASSERT_EQ(sz[1], 32u);

    std::vector<GLubyte> ref;
    ref.reserve(sz[0] * sz[1] * 4);
    for (const auto& row : refBitmap) {
        for (const auto& px : row) {
            ref.insert(ref.end(), {static_cast<GLubyte>(px.r), static_cast<GLubyte>(px.g),
                                   static_cast<GLubyte>(px.b), static_cast<GLubyte>(px.a)});
        }
    }
    compareBitmaps(FreeImage::GetBits(bitmap.get()), ref.data(), sz[0], sz[1]);
}

TEST_F(GLBaseTest, LoadImgSuccess) {
    checkBitmap(loadBitmap(testData("freeimage_test_img.png")));
}

TEST_F(GLBaseTest, LoadImgFromMem) {
    std::vector<uint8_t> vp;
    AssetLoader::setAssetPath("resdata");
    AssetLoader::loadAssetToMem(vp, std::filesystem::path("test") / "freeimage_test_img.png");
    checkBitmap(BitmapPtr(FreeImage::Load(vp)));
}

TEST_F(GLBaseTest, CropAndScale) {
    FreeImage::CropAndScale(testData("FullHD_Pattern_24bit.png").string(), {100, 100}, {400, 400}, {400, 400},
                                 "FullHD_cropped_rgba.png");
    compareTwoFiles("FullHD_cropped_rgba.png", testData("FullHD_cropped_rgba_ref.png"));
}

}
