#include "AssetTestCommon.h"

using namespace std;

namespace ara::GLBaseUnitTest::AssetImageSourceTest {

using namespace AssetTest;

static const string kDir = "asset_ut_AssetImageSource";

using AssetImageSourceTest = AssetResTest;

TEST_F(AssetImageSourceTest, LoadsImageAndParsesParameters) {
    ASSERT_NO_FATAL_FAILURE(initGLBase(kDir, R"(
plain {imgsrc:"loadTexTest.png"}
gridSquare {imgsrc:"loadTexTest.png" grid:16 mipmaps:3}
gridRect {imgsrc:"loadTexTest.png" grid:8,4}
viaSrc {imgsrc src:"loadTexTest.png"}
)", {"loadTexTest.png"}));
    ASSERT_TRUE(am->isOK());

    struct Case { string name; glm::ivec2 grid; int mipMaps; };
    for (const auto& c : vector<Case>{{"plain", {1, 1}, 1}, {"gridSquare", {16, 16}, 3}, {"gridRect", {8, 4}, 1},
                                      {"viaSrc", {1, 1}, 1}}) {
        const auto img = am->findNode<AssetImageSource>(c.name);
        ASSERT_NE(img, nullptr) << c.name;
        EXPECT_EQ(img->m_imgPath, "loadTexTest.png") << c.name;
        EXPECT_EQ(glm::ivec2(img->m_gridSize[0], img->m_gridSize[1]), c.grid) << c.name;
        EXPECT_EQ(img->m_mipMaps, c.mipMaps) << c.name;
        EXPECT_EQ(img->getType(), AssetImageBase::Type::simple);

        EXPECT_TRUE(img->isOK()) << c.name;
        EXPECT_EQ(img->getTexSize(), glm::ivec2(64, 64)) << c.name;
        EXPECT_EQ(glm::ivec2(img->getSrcPixSize()[0], img->getSrcPixSize()[1]), glm::ivec2(64, 64));
        EXPECT_EQ(glm::ivec2(img->getSectionSize()[0], img->getSectionSize()[1]), glm::ivec2(64, 64));
        EXPECT_EQ(glm::ivec2(img->getSectionPos()[0], img->getSectionPos()[1]), glm::ivec2(0, 0));
        ASSERT_NE(img->getTexture(), nullptr);
        EXPECT_NE(img->getTexID(), 0u);
        EXPECT_EQ(img->getTexID(), img->getTexture()->getId());
        EXPECT_TRUE(glIsTexture(img->getTexID()));
    }

    // every image source has its own texture
    EXPECT_NE(am->findNode<AssetImageSource>("plain")->getTexID(), am->findNode<AssetImageSource>("gridRect")->getTexID());
}

TEST_F(AssetImageSourceTest, MissingImageFileIsNotOK) {
    ASSERT_NO_FATAL_FAILURE(initGLBase(kDir, R"(img {imgsrc:"doesNotExist.png"})"));
    const auto img = am->findNode<AssetImageSource>("img");
    ASSERT_NE(img, nullptr);
    EXPECT_FALSE(img->isOK());
    EXPECT_EQ(img->getTexSize(), glm::ivec2(0, 0));
    EXPECT_FALSE(img->onLoad());
    EXPECT_FALSE(img->onResourceChange(false, "doesNotExist.png"));
    EXPECT_FALSE(img->onResourceChange(true, "doesNotExist.png"));
}

TEST_F(AssetImageSourceTest, ReloadOnResourceChange) {
    ASSERT_NO_FATAL_FAILURE(initGLBase(kDir, R"(img {imgsrc:"tex.png"})"));
    const auto img = am->findNode<AssetImageSource>("img");
    ASSERT_NE(img, nullptr);
    EXPECT_FALSE(img->isOK());

    // file appears later -> onResourceChange loads it
    filesystem::copy_file(testData("typoGlyphTest.png"), resRoot(kDir) / "tex.png");
    EXPECT_TRUE(img->onResourceChange(false, "tex.png"));
    EXPECT_TRUE(img->isOK());
    EXPECT_EQ(img->getTexSize(), glm::ivec2(168, 25));
}

TEST_F(AssetImageSourceTest, InvalidDefinitionsFailLoading) {
    for (const auto& src : {R"(img {imgsrc grid:4})", R"(img {imgsrc:"loadTexTest.png" grid:0})",
                            R"(img {imgsrc:"loadTexTest.png" grid:4,-1})"}) {
        ASSERT_NO_FATAL_FAILURE(initGLBase(kDir, src, {"loadTexTest.png"}));
        EXPECT_FALSE(am->isOK()) << src;
        TearDown();
    }
}

TEST_F(AssetImageSourceTest, IsClass) {
    ASSERT_NO_FATAL_FAILURE(initGLBase(kDir, R"(
a {imgsrc:"loadTexTest.png"}
b {src:"loadTexTest.png"}
)", {"loadTexTest.png"}));
    EXPECT_NE(am->findNode<AssetImageSource>("a"), nullptr);
    EXPECT_EQ(am->findNode<AssetImageSource>("b"), nullptr);
    EXPECT_EQ(am->img("b"), nullptr);
}

}  // namespace ara::GLBaseUnitTest::AssetImageSourceTest
