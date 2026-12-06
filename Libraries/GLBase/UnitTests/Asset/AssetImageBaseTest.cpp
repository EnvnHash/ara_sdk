#include "AssetTestCommon.h"

using namespace std;

namespace ara::GLBaseUnitTest::AssetImageBaseTest {

/// exposes the protected layout members
class TestImage : public AssetImageBase {
public:
    TestImage() : AssetImageBase("img", nullptr) {}
    int* getSectionPos() override { return m_secPos; }

    void set(Dist dist, int offset, int verDefault, map<int, int> ver) {
        m_dist          = dist;
        m_distPixOffset = offset;
        m_verDefault    = verDefault;
        m_ver           = std::move(ver);
    }

    int m_secPos[2] = {10, 20};
};

TEST(AssetImageBaseTest, Defaults) {
    AssetImageBase img("img", nullptr);
    EXPECT_EQ(img.getTexture(), nullptr);
    EXPECT_EQ(img.getTexID(), 0u);
    EXPECT_EQ(img.getTexSize(), glm::ivec2(0));
    EXPECT_EQ(img.getType(), AssetImageBase::Type::none);
    EXPECT_EQ(img.getDist(), AssetImageBase::Dist::none);
    EXPECT_EQ(img.getDistPixOffset(), 0);
    for (const auto p : {img.getSrcPixSize(), img.getSectionSize(), img.getSectionPos(), img.getSectionSep()}) {
        ASSERT_NE(p, nullptr);
        EXPECT_EQ(p[0], 0);
        EXPECT_EQ(p[1], 0);
    }
    EXPECT_EQ(img.getVer(5), 0);
    EXPECT_EQ(img.getVerPos(5), (array<int, 2>{0, 0}));
}

TEST(AssetImageBaseTest, GetVerPos) {
    struct Case { AssetImageBase::Dist dist; int ver; array<int, 2> expected; };
    // offset 8, default version 3, version map {0->0, 1->2}
    const vector<Case> cases{
        {AssetImageBase::Dist::none, 1, {10, 20}},
        {AssetImageBase::Dist::horz, 0, {10, 20}},
        {AssetImageBase::Dist::horz, 1, {26, 20}},
        {AssetImageBase::Dist::horz, 9, {34, 20}},  // unknown version -> default
        {AssetImageBase::Dist::vert, 1, {10, 36}},
        {AssetImageBase::Dist::vert, 9, {10, 44}},
    };
    for (const auto& c : cases) {
        TestImage img;
        img.set(c.dist, 8, 3, {{0, 0}, {1, 2}});
        EXPECT_EQ(img.getVerPos(c.ver), c.expected) << "dist " << static_cast<int>(c.dist) << " ver " << c.ver;
    }
}

}  // namespace ara::GLBaseUnitTest::AssetImageBaseTest
