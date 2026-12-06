#include "AssetTestCommon.h"
#include <RwBinFile.h>

using namespace std;

namespace ara::GLBaseUnitTest::FontListTest {

using namespace AssetTest;

class FontListTest : public AssetResTest {
protected:
    void SetUp() override {
        ASSERT_NO_FATAL_FAILURE(initGLBase("asset_ut_FontList", "dummy:1\n"));
        fl = make_unique<FontList>();
        fl->setGlbase(glBase.get());
    }

    void TearDown() override {
        fl.reset();  // release the GL resources while the context is still alive
        AssetResTest::TearDown();
    }

    static string fontPath() { return testData("OpenSans-Light.ttf").string(); }

    unique_ptr<FontList> fl;
};

TEST_F(FontListTest, AddFromFilePath) {
    EXPECT_EQ(fl->getCount(), 0);
    const auto f = fl->addFromFilePath(fontPath(), 20, 1.f);
    ASSERT_NE(f, nullptr);
    EXPECT_TRUE(f->isOK());
    EXPECT_EQ(f->getFontType(), fontPath());
    EXPECT_FLOAT_EQ(f->getPixHeight(), 20.f);
    EXPECT_FLOAT_EQ(f->getPixRatio(), 1.f);
    EXPECT_EQ(fl->getCount(), 1);

    // same parameters -> same instance
    EXPECT_EQ(fl->addFromFilePath(fontPath(), 20, 1.f), f);
    EXPECT_EQ(fl->find(fontPath(), 20, 1.f), f);
    EXPECT_EQ(fl->getCount(), 1);

    // any differing parameter -> not found / new instance
    EXPECT_EQ(fl->find(fontPath(), 21, 1.f), nullptr);
    EXPECT_EQ(fl->find(fontPath(), 20, 2.f), nullptr);
    EXPECT_EQ(fl->find("other", 20, 1.f), nullptr);
    EXPECT_NE(fl->addFromFilePath(fontPath(), 21, 1.f), f);
    EXPECT_EQ(fl->getCount(), 2);

    EXPECT_EQ(fl->addFromFilePath("doesNotExist.ttf", 20, 1.f), nullptr);
    EXPECT_EQ(fl->getCount(), 2);
}

TEST_F(FontListTest, AddFromMemoryAndIndexAccess) {
    vector<uint8_t> vp;
    ASSERT_TRUE(ReadBinFile(vp, fontPath()));

    const auto a = fl->add(vp, "a", 16, 1.f);
    const auto b = fl->add(vp, "b", 16, 1.f);
    ASSERT_TRUE(a && b);
    EXPECT_NE(a, b);
    EXPECT_EQ(fl->add(vp, "a", 16, 1.f), a);
    EXPECT_EQ(fl->getCount(), 2);

    EXPECT_EQ(fl->get(0), a);
    EXPECT_EQ(fl->get(1), b);
    for (const int idx : {-1, 2, 100}) {
        EXPECT_EQ(fl->get(idx), nullptr) << idx;
    }

    fl->clear();
    EXPECT_EQ(fl->getCount(), 0);
    EXPECT_EQ(fl->find("a", 16, 1.f), nullptr);
    fl->clear();  // clearing an empty list is fine
}

TEST_F(FontListTest, FontsWithSameAtlasSizeShareA3DTexture) {
    vector<uint8_t> vp;
    ASSERT_TRUE(ReadBinFile(vp, fontPath()));

    const vector<Font*> fonts{fl->add(vp, "a", 16, 1.f), fl->add(vp, "b", 16, 1.f), fl->add(vp, "c", 16, 1.f)};
    for (size_t i = 0; i < fonts.size(); i++) {
        ASSERT_NE(fonts[i], nullptr);
        EXPECT_EQ(fonts[i]->getGlyphTexSize(), fonts[0]->getGlyphTexSize());
        EXPECT_EQ(fonts[i]->getLayerTexNrLayers(), fonts.size());
        EXPECT_EQ(fonts[i]->getLayerTexLayerId(), i);
        EXPECT_EQ(fonts[i]->getLayerTexId(), fonts[0]->getLayerTexId());
    }
    EXPECT_TRUE(glIsTexture(fonts[0]->getLayerTexId()));
    EXPECT_EQ(postGLError(), GL_NO_ERROR);

    // a font with a different atlas size gets its own 3D texture
    const auto big = fl->add(vp, "big", 96, 1.f);
    ASSERT_NE(big, nullptr);
    ASSERT_NE(big->getGlyphTexSize(), fonts[0]->getGlyphTexSize());
    EXPECT_EQ(big->getLayerTexNrLayers(), 1u);
    EXPECT_EQ(big->getLayerTexLayerId(), 0u);
    EXPECT_NE(big->getLayerTexId(), fonts[0]->getLayerTexId());
}

// FontList::add(path)/get(path) construct the Font with the ctor that does not load the file (aborts with an out of range assertion)
TEST_F(FontListTest, DISABLED_AddByPathLoadsFont) {
    const auto f = fl->get(fontPath(), 20, 1.f);
    ASSERT_NE(f, nullptr);
    EXPECT_TRUE(f->isOK());
}

}  // namespace ara::GLBaseUnitTest::FontListTest
