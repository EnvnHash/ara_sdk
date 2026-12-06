#include "AssetTestCommon.h"

using namespace std;

namespace ara::GLBaseUnitTest::AssetImageSectionTest {

using namespace AssetTest;

static const string kDir = "asset_ut_AssetImageSection";

static glm::ivec2 vec(const int* v) { return {v[0], v[1]}; }
static glm::ivec2 vec(const array<int, 2>& v) { return {v[0], v[1]}; }

class AssetImageSectionTest : public AssetResTest {
protected:
    void init(const string& res) { ASSERT_NO_FATAL_FAILURE(initGLBase(kDir, res, {"loadTexTest.png"})); }

    AssetImageSection* section(const string& path) {
        const auto s = am->findNode<AssetImageSection>(path);
        EXPECT_NE(s, nullptr) << path;
        return s;
    }
};

TEST_F(AssetImageSectionTest, SectionGeometry) {
    ASSERT_NO_FATAL_FAILURE(init(R"(
icons {imgsrc:"loadTexTest.png" grid:16
    a {img pos:1,2 size:32,16 sep:2}
    b {img pos:0,3 size:20}
    framed {img frame pos:2,0 size:8,8 sep:1,3}
}
)"));
    ASSERT_TRUE(am->isOK());

    struct Case { string name; glm::ivec2 pos, pixPos, size, sep; AssetImageBase::Type type; };
    const vector<Case> cases{
        {"a", {1, 2}, {16, 32}, {32, 16}, {2, 2}, AssetImageBase::Type::simple},
        {"b", {0, 3}, {0, 48}, {20, 20}, {0, 0}, AssetImageBase::Type::simple},
        {"framed", {2, 0}, {32, 0}, {8, 8}, {1, 3}, AssetImageBase::Type::frame},
    };

    const auto src = am->findNode<AssetImageSource>("icons");
    ASSERT_NE(src, nullptr);

    for (const auto& c : cases) {
        const auto s = section("icons." + c.name);
        ASSERT_NE(s, nullptr);
        EXPECT_EQ(vec(s->m_pos), c.pos) << c.name;
        EXPECT_EQ(vec(s->getSectionPos()), c.pixPos) << c.name;
        EXPECT_EQ(vec(s->getSectionSize()), c.size) << c.name;
        EXPECT_EQ(vec(s->getSectionSep()), c.sep) << c.name;
        EXPECT_EQ(s->getType(), c.type) << c.name;
        EXPECT_EQ(s->getDist(), AssetImageBase::Dist::none) << c.name;
        EXPECT_EQ(vec(s->getVerPos(3)), c.pixPos) << c.name;

        // texture is shared with the image source
        EXPECT_TRUE(s->isOK());
        EXPECT_EQ(s->m_imgSrc, src);
        EXPECT_EQ(s->getTexture(), src->getTexture());
        EXPECT_EQ(s->getTexID(), src->getTexID());
        EXPECT_EQ(vec(s->getSrcPixSize()), glm::ivec2(64, 64));
        EXPECT_EQ(am->img("icons." + c.name), s);
    }
}

TEST_F(AssetImageSectionTest, Versions) {
    ASSERT_NO_FATAL_FAILURE(init(R"(
icons {imgsrc:"loadTexTest.png" grid:16
    vstrip {img pos:1,1 size:16 vdist:20 ver:0,2,5 default:1}
    hstrip {img pos:0,0 size:16 hdist:16 default:2}
}
)"));
    const auto v = section("icons.vstrip");
    const auto h = section("icons.hstrip");
    ASSERT_TRUE(v && h);

    EXPECT_EQ(v->getDist(), AssetImageBase::Dist::vert);
    EXPECT_EQ(v->getDistPixOffset(), 20);
    const vector<pair<int, int>> verCases{{0, 0}, {1, 2}, {2, 5}, {3, 1}, {-1, 1}};
    for (const auto& [ver, idx] : verCases) {
        EXPECT_EQ(v->getVer(ver), idx) << ver;
        EXPECT_EQ(vec(v->getVerPos(ver)), glm::ivec2(16, 16 + 20 * idx)) << ver;
    }

    EXPECT_EQ(h->getDist(), AssetImageBase::Dist::horz);
    EXPECT_EQ(h->getDistPixOffset(), 16);
    EXPECT_EQ(h->getVer(0), 2);
    EXPECT_EQ(vec(h->getVerPos(0)), glm::ivec2(32, 0));
}

TEST_F(AssetImageSectionTest, ExplicitImageSource) {
    ASSERT_NO_FATAL_FAILURE(init(R"(
icons {imgsrc:"loadTexTest.png" grid:16
}
byImg {img:icons pos:1,1 size:8}
bySrc {img src:icons pos:2,3 size:8}
)"));
    ASSERT_TRUE(am->isOK());
    const auto src = am->findNode<AssetImageSource>("icons");
    for (const auto& [name, pixPos] : vector<pair<string, glm::ivec2>>{{"byImg", {16, 16}}, {"bySrc", {32, 48}}}) {
        const auto s = section(name);
        ASSERT_NE(s, nullptr);
        EXPECT_EQ(s->m_imgSrc, src) << name;
        EXPECT_EQ(vec(s->getSectionPos()), pixPos) << name;
    }
}

// sections referencing an image source declared later in the file are processed before the source parsed its grid,
// so the default grid of 1 is used for the pixel position
TEST_F(AssetImageSectionTest, DISABLED_ImageSourceDeclaredAfterSection) {
    ASSERT_NO_FATAL_FAILURE(init(R"(
early {img:late pos:1,1 size:8}
late {imgsrc:"loadTexTest.png" grid:16}
)"));
    const auto s = section("early");
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(vec(s->getSectionPos()), glm::ivec2(16, 16));
}

TEST_F(AssetImageSectionTest, InvalidDefinitionsFailLoading) {
    for (const auto& res : {
             "icons {imgsrc:\"loadTexTest.png\"\n s {img pos:-1,0 size:8}\n}",  // negative pos
             "icons {imgsrc:\"loadTexTest.png\"\n s {img pos:1,1}\n}",          // no size
             "icons {imgsrc:\"loadTexTest.png\"\n s {img pos:1,1 size:0,8}\n}", // zero size
             "s {img pos:0,0 size:8}",                                          // no image source parent
             "c:rgb(0,0,0)\ns {img:c pos:0,0 size:8}",                          // img refers to non-imgsrc
             "s {img:nothing pos:0,0 size:8}",                                  // img refers to missing node
             "c:rgb(0,0,0)\ns {img src:c pos:0,0 size:8}",                      // src refers to non-imgsrc
         }) {
        ASSERT_NO_FATAL_FAILURE(init(res));
        EXPECT_FALSE(am->isOK()) << res;
        TearDown();
    }
}

}  // namespace ara::GLBaseUnitTest::AssetImageSectionTest
