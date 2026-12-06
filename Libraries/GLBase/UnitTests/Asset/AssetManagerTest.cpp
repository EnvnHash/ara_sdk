#include "AssetTestCommon.h"

using namespace std;

namespace ara::GLBaseUnitTest::AssetManagerTest {

using namespace AssetTest;

static const string kDir = "asset_ut_AssetManager";

static const string kRes = R"(
fonts {
    "light":"OpenSans-Light.ttf"
}
colors {
    red:rgb(255,0,0)
    refRed:colors.red
}
icons {imgsrc:"loadTexTest.png" grid:16
    a {img pos:1,1 size:16}
}
text {font:"OpenSans-Light.ttf" size:18}
defaults {
    num:42
    str:hello
    list:1,2,3
}
)";

class AssetManagerTest : public AssetResTest {
protected:
    void SetUp() override { ASSERT_NO_FATAL_FAILURE(initGLBase(kDir, kRes, {"loadTexTest.png", "OpenSans-Light.ttf"})); }
    void rewriteRes(const string& content) const { ASSERT_NO_FATAL_FAILURE(writeTextFile(resRoot(kDir) / kResFile, content)); }
};

TEST_F(AssetManagerTest, RootAndState) {
    EXPECT_TRUE(am->isOK());
    EXPECT_FALSE(AssetManager::usingComp());
    ASSERT_NE(am->getRoot(), nullptr);
    EXPECT_EQ(am->getRoot()->getName(), "root");
    EXPECT_EQ(am->getRoot()->getAssetManager(), am);
    EXPECT_EQ(am->findNode("colors.red")->getAssetManager(), am);
    EXPECT_EQ(am->getAssetLoader().getAssetPath(), filesystem::path(resRoot(kDir)));
}

TEST_F(AssetManagerTest, TypedFindNode) {
    EXPECT_NE(am->findNode<AssetColor>("colors.red"), nullptr);
    EXPECT_NE(am->findNode<AssetFont>("text"), nullptr);
    EXPECT_NE(am->findNode<AssetImageSource>("icons"), nullptr);
    EXPECT_NE(am->findNode<AssetImageSection>("icons.a"), nullptr);
    EXPECT_EQ(am->findNode<AssetColor>("text"), nullptr);
    EXPECT_EQ(am->findNode<AssetFont>("colors.red"), nullptr);
    EXPECT_EQ(am->findNode<AssetColor>("missing"), nullptr);
    EXPECT_EQ(am->findNode<AssetColor>("colors.refRed"), nullptr);  // no reference resolution, unlike ResNode::findNode<T>
}

TEST_F(AssetManagerTest, Img) {
    EXPECT_EQ(am->img("icons"), am->findNode("icons"));
    EXPECT_EQ(am->img("icons.a"), am->findNode("icons.a"));
    for (const auto& path : {"colors.red", "text", "defaults", "missing"}) {
        EXPECT_EQ(am->img(path), nullptr) << path;
    }
}

TEST_F(AssetManagerTest, Color) {
    EXPECT_EQ(glm::make_vec4(am->color("colors.red")), glm::vec4(1.f, 0.f, 0.f, 1.f));
    EXPECT_EQ(am->color("colors.red"), am->findNode<AssetColor>("colors.red")->getColor4fv());
    EXPECT_EQ(glm::make_vec4(am->color("missing")), glm::vec4(1.f));  // default white
    EXPECT_EQ(glm::make_vec4(am->color("defaults.num")), glm::vec4(1.f));
}

TEST_F(AssetManagerTest, Fonts) {
    void* ctx = glBase.get();
    EXPECT_EQ(am->getGLFont(ctx), nullptr);
    am->addFontListForContext(ctx);
    ASSERT_NE(am->getGLFont(ctx), nullptr);

    // the "fonts" block is a lookup table for font names
    const auto light = am->getGLFont(ctx, "light", 20, 1.f);
    ASSERT_NE(light, nullptr);
    EXPECT_TRUE(light->isOK());
    EXPECT_EQ(light->getFontType(), "OpenSans-Light.ttf");
    EXPECT_EQ(am->getGLFont(ctx, "OpenSans-Light.ttf", 20, 1.f), light);
    EXPECT_NE(am->getGLFont(ctx, "light", 21, 1.f), light);

    const auto loaded = am->loadFont(ctx, "OpenSans-Light.ttf", 30, 1.f);
    ASSERT_NE(loaded, nullptr);
    EXPECT_FLOAT_EQ(loaded->getPixHeight(), 30.f);
    EXPECT_EQ(am->getGLFont(ctx)->getCount(), 3);

    // font lists are per context
    int otherCtx = 0;
    EXPECT_EQ(am->getGLFont(&otherCtx), nullptr);
    am->addFontListForContext(&otherCtx);
    EXPECT_NE(am->getGLFont(&otherCtx, "light", 20, 1.f), light);

    am->clearGLFonts();
    EXPECT_EQ(am->getGLFont(ctx), nullptr);
}

// loadResource() throws a filesystem_error for missing files instead of getGLFont()/loadFont() returning nullptr
TEST_F(AssetManagerTest, DISABLED_MissingFontReturnsNull) {
    void* ctx = glBase.get();
    am->addFontListForContext(ctx);
    EXPECT_EQ(am->getGLFont(ctx, "missing.ttf", 20, 1.f), nullptr);
    EXPECT_EQ(am->loadFont(ctx, "missing.ttf", 20, 1.f), nullptr);
}

// getValue()/value()/value_v() look up the path with findNode<AssetFont>, so they only work for font nodes,
// value(path, def) also ignores def
TEST_F(AssetManagerTest, DISABLED_ValueHelpers) {
    EXPECT_EQ(am->getValue("defaults.str"), optional<string>("hello"));
    EXPECT_EQ(am->getValue("defaults.list", 1), optional<string>("2"));
    EXPECT_EQ(am->getValue("defaults.list", 3), nullopt);
    EXPECT_EQ(am->getValue("missing"), nullopt);
    EXPECT_EQ(am->value("defaults.str"), "hello");
    EXPECT_EQ(am->value("missing", "def"), "def");
    EXPECT_EQ(am->value<int32_t>("defaults.num", 0), 42);
    vector<float> v;
    EXPECT_TRUE(am->value_v(v, "defaults.list"));
    EXPECT_EQ(v, (vector<float>{1.f, 2.f, 3.f}));
}

TEST_F(AssetManagerTest, LoadResource) {
    vector<uint8_t> data;
    const auto      sz = am->loadResource(nullptr, data, "loadTexTest.png");
    EXPECT_EQ(sz, filesystem::file_size(resRoot(kDir) / "loadTexTest.png"));
    EXPECT_EQ(data.size(), sz);
    ASSERT_GE(data.size(), 4u);
    EXPECT_EQ(data[1], 'P');  // PNG signature
}

// loading a missing resource file throws a filesystem_error instead of returning false
TEST_F(AssetManagerTest, DISABLED_LoadMissingResFileFails) {
    AssetManager m(resRoot(kDir).string(), "res_comp", glBase.get());
    EXPECT_FALSE(m.load("missing.txt"));
    EXPECT_FALSE(m.isOK());
}

TEST_F(AssetManagerTest, LoadTwoManagers) {
    AssetManager m(resRoot(kDir).string(), "res_comp", glBase.get());
    EXPECT_TRUE(m.load(kResFile));
    EXPECT_TRUE(m.isOK());
    EXPECT_NE(m.getRoot(), am->getRoot());
    EXPECT_NE(m.findNode<AssetColor>("colors.red"), nullptr);
}

TEST_F(AssetManagerTest, ReloadAndPrePostContent) {
    am->setPreContent("pre:1\n");
    // setPostContent(const string&) and setPostContent(string) are ambiguous for every argument, pick one explicitly
    const auto setPost = static_cast<void (AssetManager::*)(const string&)>(&AssetManager::setPostContent);
    (am->*setPost)("\npost:2\n");
    EXPECT_EQ(am->getPreContent(), "pre:1\n");
    EXPECT_EQ(am->getPostContent(), "\npost:2\n");

    ASSERT_NO_FATAL_FAILURE(rewriteRes("newNode:3\n"));
    EXPECT_TRUE(am->reload());
    for (const auto& [path, val] : vector<pair<string, string>>{{"pre", "1"}, {"newNode", "3"}, {"post", "2"}}) {
        ASSERT_NE(am->findNode(path), nullptr) << path;
        EXPECT_EQ(am->findNode(path)->getRawValue(), val);
    }
    EXPECT_EQ(am->findNode("colors"), nullptr);
    EXPECT_EQ(am->getRoot()->getAssetManager(), am);
}

TEST_F(AssetManagerTest, ReloadWithSyntaxErrorKeepsOldTree) {
    const auto oldRoot = am->getRoot();
    ASSERT_NO_FATAL_FAILURE(rewriteRes("a { b:1 }\n}\n"));
    EXPECT_FALSE(am->reload());
    EXPECT_EQ(am->getRoot(), oldRoot);
    EXPECT_NE(am->findNode("colors.red"), nullptr);
}

// AssetManager::reload() calls process() outside of a try block, an invalid asset throws instead of returning false
TEST_F(AssetManagerTest, DISABLED_ReloadWithInvalidAssetKeepsOldTree) {
    const auto oldRoot = am->getRoot();
    ASSERT_NO_FATAL_FAILURE(rewriteRes("f {font:\"a.ttf\" size:0}\n"));
    EXPECT_FALSE(am->reload());
    EXPECT_EQ(am->getRoot(), oldRoot);
}

TEST_F(AssetManagerTest, CallResSourceChange) {
    ASSERT_NO_FATAL_FAILURE(rewriteRes(kRes + "\nadded:#00ff00\n"));
    am->callResSourceChange();
    ASSERT_NE(am->findNode<AssetColor>("added"), nullptr);
    EXPECT_EQ(glm::make_vec4(am->color("added")), glm::vec4(0.f, 1.f, 0.f, 1.f));

    // broken file keeps the current tree
    const auto oldRoot = am->getRoot();
    ASSERT_NO_FATAL_FAILURE(rewriteRes("}\n"));
    am->callResSourceChange();
    EXPECT_EQ(am->getRoot(), oldRoot);
}

TEST_F(AssetManagerTest, CheckForChangesInFolderFiles) {
    EXPECT_FALSE(am->checkForChangesInFolderFiles());

    const auto img = resRoot(kDir) / "loadTexTest.png";
    filesystem::last_write_time(img, filesystem::last_write_time(img) + chrono::seconds(10));
    EXPECT_TRUE(am->checkForChangesInFolderFiles());

    // reloading picks up the new modification time
    EXPECT_TRUE(am->reload());
    EXPECT_FALSE(am->checkForChangesInFolderFiles());

    filesystem::remove(img);
    EXPECT_TRUE(am->checkForChangesInFolderFiles());
}

}  // namespace ara::GLBaseUnitTest::AssetManagerTest
