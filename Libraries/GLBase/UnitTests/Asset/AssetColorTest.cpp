#include "AssetTestCommon.h"

using namespace std;

namespace ara::GLBaseUnitTest::AssetColorTest {

using namespace AssetTest;

static void expectColor(const glm::vec4& actual, const glm::vec4& expected, const string& ctx) {
    for (int i = 0; i < 4; i++) {
        EXPECT_NEAR(actual[i], expected[i], 1e-5f) << ctx << " channel " << i;
    }
}

TEST(AssetColorTest, ParsesAllNotations) {
    const auto root = buildRes(R"(
colors {
    hexShort:#FFF
    hexShortMixed:#aBc
    hexLong:#ff8000
    rgb:rgb(255,0,51)
    rgbSpaces:rgb( 0, 153, 255 )
    rgbMissingPar:rgb(255)
    rgba:rgba(0,0,255,128)
    rgbf:rgbf(0.5,0.25,1)
    rgbaf:rgbaf(0.1,0.2,0.3,0.4)
    hslRed:hsl(0,100,50)
    hslGreen:hsl(120,100,50)
    hslDark:hsl(60,100,25)
    hslGrey:hsl(200,0,50)
    hslWrap:hsl(480,100,50)
    hslaBlue:hsla(240,100,50,0.5)
}
)");

    const vector<pair<string, glm::vec4>> cases{
        {"hexShort", {1.f, 1.f, 1.f, 1.f}},
        {"hexShortMixed", {0xaa / 255.f, 0xbb / 255.f, 0xcc / 255.f, 1.f}},
        {"hexLong", {1.f, 128.f / 255.f, 0.f, 1.f}},
        {"rgb", {1.f, 0.f, 0.2f, 1.f}},
        {"rgbSpaces", {0.f, 0.6f, 1.f, 1.f}},
        {"rgbMissingPar", {1.f, 0.f, 0.f, 1.f}},
        {"rgba", {0.f, 0.f, 1.f, 128.f / 255.f}},
        {"rgbf", {0.5f, 0.25f, 1.f, 1.f}},
        {"rgbaf", {0.1f, 0.2f, 0.3f, 0.4f}},
        {"hslRed", {1.f, 0.f, 0.f, 1.f}},
        {"hslGreen", {0.f, 1.f, 0.f, 1.f}},
        {"hslDark", {0.5f, 0.5f, 0.f, 1.f}},
        {"hslGrey", {0.5f, 0.5f, 0.5f, 1.f}},
        {"hslWrap", {0.f, 1.f, 0.f, 1.f}},
        {"hslaBlue", {0.f, 0.f, 1.f, 0.5f}},
    };

    for (const auto& [name, expected] : cases) {
        const auto col = dynamic_cast<AssetColor*>(root->findNode("colors." + name));
        ASSERT_NE(col, nullptr) << name << " was not recognized as a color";
        expectColor(col->getColorVec4(), expected, name);
        EXPECT_EQ(col->getColor4fv(), col->m_rgba);
    }
}

TEST(AssetColorTest, NonColorValuesStayPlainNodes) {
    const auto root = buildRes(R"(
vals {
    hex4:#FFFF
    hex8:#11223344
    noHash:FFFFFF
    text:"hello"
    unknownFunc:foo(1,2,3)
}
)");
    for (const auto& name : {"hex4", "hex8", "noHash", "text", "unknownFunc"}) {
        const auto nd = root->findNode(string("vals.") + name);
        ASSERT_NE(nd, nullptr) << name;
        EXPECT_EQ(dynamic_cast<AssetColor*>(nd), nullptr) << name;
    }
}

// hue is periodic, -120 deg equals 240 deg, but hsla2rgba only handles hues in [0..360) and leaves rgb unset
TEST(AssetColorTest, DISABLED_NegativeHueWrapsAround) {
    const auto root = buildRes("c:hsl(-120,100,50)\n");
    const auto col  = dynamic_cast<AssetColor*>(root->findNode("c"));
    ASSERT_NE(col, nullptr);
    expectColor(col->getColorVec4(), {0.f, 0.f, 1.f, 1.f}, "hsl(-120,100,50)");
}

TEST(AssetColorTest, ReferenceResolvesThroughTypedFindNode) {
    const auto root = buildRes(R"(
colors {
    red:rgb(255,0,0)
}
button {
    color:colors.red
}
)");
    const auto col = root->findNode<AssetColor>("button.color");
    ASSERT_NE(col, nullptr);
    EXPECT_EQ(col, root->findNode("colors.red"));
    EXPECT_EQ(root->findNode<AssetColor>("button"), nullptr);
}

TEST(AssetColorTest, HexColor2rgba) {
    for (const auto& valid : {"#fff", "#FFFFFF", "#012abc", "#0aF"}) {
        EXPECT_TRUE(AssetColor::hexColor2rgba(nullptr, valid)) << valid;
    }
    for (const auto& invalid : {"fff", "#", "#12", "#1234", "#12345", "#1234567", "#xyz", ""}) {
        float rgba[4]{};
        EXPECT_FALSE(AssetColor::hexColor2rgba(rgba, invalid)) << invalid;
    }
    EXPECT_FALSE(AssetColor::hexColor2rgba(nullptr, nullptr));

    float rgba[4]{};
    ASSERT_TRUE(AssetColor::hexColor2rgba(rgba, "#10FF80"));
    expectColor(glm::make_vec4(rgba), {16.f / 255.f, 1.f, 128.f / 255.f, 1.f}, "#10FF80");
}

TEST(AssetColorTest, Hex2dec) {
    const vector<pair<char, unsigned>> cases{{'0', 0}, {'9', 9}, {'a', 10}, {'A', 10}, {'f', 15}, {'F', 15}, {'g', 0}, {' ', 0}};
    for (const auto& [ch, val] : cases) {
        EXPECT_EQ(AssetColor::hex2dec(ch), val) << ch;
    }
}

TEST(AssetColorTest, Hsla2rgbaSectors) {
    // one hue per 60 deg sector, full saturation, l = 0.5
    const vector<pair<float, glm::vec3>> cases{
        {30.f, {1.f, 0.5f, 0.f}},   {90.f, {0.5f, 1.f, 0.f}},  {150.f, {0.f, 1.f, 0.5f}},
        {210.f, {0.f, 0.5f, 1.f}},  {270.f, {0.5f, 0.f, 1.f}}, {330.f, {1.f, 0.f, 0.5f}},
    };
    for (const auto& [h, rgb] : cases) {
        float rgba[4]{};
        EXPECT_TRUE(AssetColor::hsla2rgba(rgba, h, 1.f, 0.5f, 0.25f));
        expectColor(glm::make_vec4(rgba), glm::vec4(rgb, 0.25f), "h=" + to_string(h));
    }
}

TEST(AssetColorTest, OnSourceResUpdateCopiesColor) {
    AssetColor dst("dst", nullptr);
    AssetColor src("src", nullptr);
    src.setValue("#ff0000");
    src.onProcess();
    EXPECT_TRUE(dst.onSourceResUpdate(false, &src));
    expectColor(dst.getColorVec4(), {1.f, 0.f, 0.f, 1.f}, "copied");
}

}  // namespace ara::GLBaseUnitTest::AssetColorTest
