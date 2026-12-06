#include "AssetTestCommon.h"

using namespace std;

namespace ara::GLBaseUnitTest::AssetFontTest {

using namespace AssetTest;

TEST(AssetFontTest, ParsesSizeFlagsAndPath) {
    const auto root = buildRes(R"(
title {font:"Fonts/verdana.ttf" size:35 bold}
comment {font:"Fonts/code.otf" size:22px italic}
both {font:"both.ttf" size:10 bold italic}
srcFont {font src:"src.ttf" size:12}
)");

    struct Case { string name; int size; unsigned flags; string path; };
    const vector<Case> cases{
        {"title", 35, AssetFont::bold, "Fonts/verdana.ttf"},
        {"comment", 22, AssetFont::italic, "Fonts/code.otf"},
        {"both", 10, AssetFont::bold | AssetFont::italic, "both.ttf"},
        {"srcFont", 12, AssetFont::none, "src.ttf"},
    };

    for (const auto& c : cases) {
        const auto f = dynamic_cast<AssetFont*>(root->findNode(c.name));
        ASSERT_NE(f, nullptr) << c.name;
        EXPECT_EQ(f->m_size, c.size) << c.name;
        EXPECT_EQ(f->m_flags, c.flags) << c.name;
        EXPECT_EQ(f->m_fontPath, c.path) << c.name;
        EXPECT_TRUE(f->isOK());
        EXPECT_TRUE(f->onLoad());
        EXPECT_TRUE(f->onResourceChange(false, c.path));
        EXPECT_FALSE(f->onResourceChange(true, c.path));
    }
}

TEST(AssetFontTest, OnlyNodesWithFontEntryAreFonts) {
    const auto root = buildRes(R"(
noFont {src:"a.ttf" size:12}
nested {
    font {size:3}
}
)");
    for (const auto& name : {"noFont", "nested", "nested.font"}) {
        EXPECT_EQ(dynamic_cast<AssetFont*>(root->findNode(name)), nullptr) << name;
    }
}

TEST(AssetFontTest, InvalidDefinitionsThrowOnProcess) {
    for (const auto& src : {R"(f {font:"a.ttf"})", R"(f {font:"a.ttf" size:0})", R"(f {font:"a.ttf" size:-4})",
                            R"(f {font size:10})"}) {
        const auto root = parseRes(src);
        root->preprocess();
        ASSERT_NE(dynamic_cast<AssetFont*>(root->findNode("f")), nullptr) << src;
        EXPECT_THROW(root->process(), runtime_error) << src;
    }
}

TEST(AssetFontTest, StyleReferenceClonesFontFields) {
    const auto root = buildRes(R"(
baseText {
    font {font:"base.ttf" size:20 bold}
}
label {
    baseText
}
)");
    const auto f = dynamic_cast<AssetFont*>(root->findNode("label.font"));
    ASSERT_NE(f, nullptr);
    EXPECT_NE(f, root->findNode("baseText.font"));
    EXPECT_EQ(f->m_fontPath, "base.ttf");
    EXPECT_EQ(f->m_size, 20);
    EXPECT_EQ(f->m_flags, static_cast<unsigned>(AssetFont::bold));
}

using AssetFontGLTest = AssetResTest;

TEST_F(AssetFontGLTest, LoadsFontThroughAssetManager) {
    ASSERT_NO_FATAL_FAILURE(initGLBase("asset_ut_AssetFont", R"(text {font:"OpenSans-Light.ttf" size:24})",
                                       {"OpenSans-Light.ttf"}));
    // AssetManager::font() always loads Fonts/verdana.ttf as fallback, provide it
    const auto fallbackPath = resRoot("asset_ut_AssetFont") / "Fonts" / "verdana.ttf";
    filesystem::create_directories(fallbackPath.parent_path());
    filesystem::copy_file(testData("OpenSans-Light.ttf"), fallbackPath);

    void* ctx = glBase.get();
    am->addFontListForContext(ctx);

    const auto f = am->font(ctx, "text", 1.f);
    ASSERT_NE(f, nullptr);
    EXPECT_TRUE(f->isOK());
    EXPECT_FLOAT_EQ(f->getPixHeight(), 24.f);
    EXPECT_EQ(f->getFontType(), "OpenSans-Light.ttf");
    EXPECT_GT(f->getTexId(), 0u);

    EXPECT_EQ(am->font(ctx, "text", 1.f), f);  // cached
    ASSERT_NE(am->getGLFont(ctx), nullptr);
    EXPECT_EQ(am->getGLFont(ctx)->getCount(), 2);  // requested font + fallback

    EXPECT_NE(am->font(ctx, "text", 2.f), f);  // different pixel ratio -> new font
    EXPECT_EQ(am->getGLFont(ctx)->getCount(), 4);

    // unknown node -> fallback font, size 20
    const auto fallback = am->font(ctx, "nonexistent", 1.f);
    ASSERT_NE(fallback, nullptr);
    EXPECT_EQ(fallback->getFontType(), "Fonts/verdana.ttf");
    EXPECT_FLOAT_EQ(fallback->getPixHeight(), 20.f);
}

}  // namespace ara::GLBaseUnitTest::AssetFontTest
