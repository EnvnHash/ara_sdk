//
// Created by sven on 18-03-26.
//

#include "GLBaseUnitTestCommon.h"
#include <Asset/AssetManager.h>
#include <Asset/AssetColor.h>

using namespace std;

namespace ara::GLBaseUnitTest::ResourceFileLoading {

static string readFile(const filesystem::path& p) {
    ifstream in(p);
    if (!in.is_open()) {
        throw runtime_error("Failed to open file for reading: " + p.string());
    }
    return {istreambuf_iterator<char>(in), istreambuf_iterator<char>()};
}

static void writeFile(const filesystem::path& p, const string& content) {
    filesystem::create_directories(p.parent_path());
    ofstream out(p);
    if (!out.is_open() || !(out << content)) {
        throw runtime_error("Failed to write file: " + p.string());
    }
}

class ResourceTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        writeFile(resFilePath(), STRINGIFY(defaults {
            width:100%
            height: 195px
            exampleText: "blabla"
            color: rgb(0,0,0)
        }

        testBlock {
            text: defaults.exampleText
            color: defaults.color
        }));
    }

    void SetUp() override {
        glBase = make_shared<GLBase>();
        glBase->setResFile(m_resFile);
        glBase->setResRootPath(m_resRootPath);
        glBase->setLoadMouseCursorIcons(false);
        glBase->setContinousChangeCheck(false);
        glBase->init();
        am = glBase->getAssetManager();
    }

    void TearDown() override {
        glBase->destroy(true);
        glBase.reset();
    }

    static filesystem::path resFilePath() { return filesystem::path(m_resRootPath) / m_resFile; }

    static void appendToResFile(const string& str) {
        auto content = readFile(resFilePath());
        if (!content.empty() && content.back() != '\n') {
            content += '\n';
        }
        writeFile(resFilePath(), content + str + "\n");
    }

    /// expects the node to be a color asset of opaque black
    void expectBlackColorNode(const string& path) const {
        const auto resCol = dynamic_cast<AssetColor*>(am->findNode(path));
        ASSERT_NE(resCol, nullptr);
        EXPECT_EQ(resCol->getColorVec4(), glm::vec4(0.f, 0.f, 0.f, 1.f));
    }

    /// registers an update callback, starts the continuous check and waits for it to pass once
    void startUpdateCheck(bool& called) const {
        glBase->startContinousCheck();
        glBase->addUpdtResCb([&called] { called = true; });
        this_thread::sleep_for(chrono::milliseconds(100));
    }

    static inline AssetManager*          am;
    static inline shared_ptr<GLBase>     glBase;
    static inline string                 m_resFile     = "test_res.txt";
    static inline string                 m_resRootPath = "test_resdata";
};

TEST_F(ResourceTest, ResourceFileBasicLoading) {
    EXPECT_EQ(glBase->init(), true);
}

TEST_F(ResourceTest, ResourceFileGetRoot) {
    EXPECT_NE(am->getRoot(), nullptr);
}

TEST_F(ResourceTest, ResourceFileGetTestBlock) {
    auto nd = am->findNode("defaults");
    EXPECT_NE(nd, nullptr);

    nd = am->findNode("testBlock");
    EXPECT_NE(nd, nullptr);
}

TEST_F(ResourceTest, ResourceFileGetRawValue) {
    const auto nd = am->findNode("testBlock");
    const auto val = nd->getValue("text");
    EXPECT_EQ(val, "defaults.exampleText");

    const auto res = am->findNode(val);
    EXPECT_NE(res, nullptr);
    EXPECT_EQ(res->getRawValue(), "blabla");
}

TEST_F(ResourceTest, ResourceFileGetColor) {
    const auto nd = am->findNode("testBlock");
    const auto col = nd->getValue("color");
    EXPECT_EQ(col, "defaults.color");
    expectBlackColorNode(col);
}

TEST_F(ResourceTest, ResourceFileValueVector) {
    vector<float> rgb;
    EXPECT_TRUE(am->findNode("defaults")->value_v(rgb, "color", 3));
    EXPECT_EQ(rgb, (vector<float>{0.f, 0.f, 0.f}));
}

TEST_F(ResourceTest, ResourceFileGetPath) {
    const auto nd = am->findNode("testBlock.color");
    EXPECT_EQ(nd->getPath(), "testBlock.color");
}

TEST_F(ResourceTest, ResourceFileGetParent) {
    const auto root = am->getRoot();
    const auto nd = am->findNode("testBlock");
    EXPECT_EQ(nd->getParent(), root);
}

TEST_F(ResourceTest, ResourceFileHasFlag) {
    const auto defaults = am->findNode("defaults");
    EXPECT_FALSE(defaults->hasFlag("some_flag"));
}

TEST_F(ResourceTest, ResourceFileIsInPixels) {
    const auto defaults = am->findNode("defaults");
    EXPECT_TRUE(defaults->isInPixels("height"));
}

TEST_F(ResourceTest, ResourceFileIsInPercent) {
    const auto defaults = am->findNode("defaults");
    EXPECT_TRUE(defaults->isInPercent("width"));
}

TEST_F(ResourceTest, ResourceFileValueTemplates) {
    const auto defaults = am->findNode("defaults");
    EXPECT_EQ(defaults->value<int32_t>("height", 0), 195);
    EXPECT_FLOAT_EQ(defaults->value<float>("width", 0.0f), 100.f);
}

TEST_F(ResourceTest, ResourceFileGetColorPars) {
    // rgb(0,0,0)
    const auto colorNode = am->findNode("defaults.color");
    EXPECT_EQ(colorNode->getParCount(), 3);
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(colorNode->getIntPar(i, -1), 0);
        EXPECT_FLOAT_EQ(colorNode->getFloatPar(i, -1.f), 0.f);
        EXPECT_EQ(colorNode->getPar(i), "0");
    }
}

TEST_F(ResourceTest, ResourceFileHasValue) {
    const auto defaults = am->findNode("defaults");
    for (const auto& key : {"width", "height", "exampleText", "color"}) {
        EXPECT_TRUE(defaults->hasValue(key)) << key;
    }
    EXPECT_FALSE(defaults->hasValue("nonexistent"));
}

TEST_F(ResourceTest, ResourceFileUpdateCheckDoNothing) {
    bool called = false;
    startUpdateCheck(called);
    this_thread::sleep_for(chrono::milliseconds(1000));
    EXPECT_FALSE(called); // nothing was changed, the update cb should not have been called
}

TEST_F(ResourceTest, ResourceFileUpdateCheckGetChange) {
    bool called = false;
    startUpdateCheck(called);

    appendToResFile("newBlock {\n}");
    this_thread::sleep_for(chrono::milliseconds(1000));
    EXPECT_TRUE(called);

    called = false;
    this_thread::sleep_for(chrono::milliseconds(1000));
    EXPECT_FALSE(called); // no more updates should occur
}

}
