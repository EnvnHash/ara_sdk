#include "AssetTestCommon.h"
#include <Asset/NodeImageBase.h>

using namespace std;

namespace ara::GLBaseUnitTest::NodeImageBaseTest {

/// exposes the protected layout members
class TestImage : public node::ImageBase {
public:
    int* getSectionPos() override { return m_secPos; }

    void set(Dist dist, int offset, int verDefault, map<int, int> ver) {
        m_Dist          = dist;
        m_DistPixOffset = offset;
        m_VerDefault    = verDefault;
        m_Ver           = std::move(ver);
    }

    int m_secPos[2] = {10, 20};
};

TEST(NodeImageBaseTest, Defaults) {
    node::ImageBase img;
    EXPECT_EQ(img.typeName(), getTypeName<node::ImageBase>());
    EXPECT_EQ(img.getTexture(), nullptr);
    EXPECT_EQ(img.getTexID(), 0u);
    EXPECT_EQ(img.getTexSize(), glm::ivec2(0));
    EXPECT_EQ(img.getType(), node::ImageBase::Type::none);
    EXPECT_EQ(img.getDist(), node::ImageBase::Dist::none);
    EXPECT_EQ(img.getDistPixOffset(), 0);
    for (const auto p : {img.getSrcPixSize(), img.getSectionSize(), img.getSectionPos(), img.getSectionSep()}) {
        ASSERT_NE(p, nullptr);
        EXPECT_EQ(p[0], 0);
        EXPECT_EQ(p[1], 0);
    }
    EXPECT_EQ(img.getVer(5), 0);
}

TEST(NodeImageBaseTest, GetVerPos) {
    using Dist = node::ImageBase::Dist;
    struct Case { Dist dist; int ver; array<int, 2> expected; };
    // offset 8, default version 3, version map {0->0, 1->2}
    const vector<Case> cases{
        {Dist::none, 1, {10, 20}},
        {Dist::horz, 0, {10, 20}},
        {Dist::horz, 1, {26, 20}},
        {Dist::horz, 9, {34, 20}},  // unknown version -> default
        {Dist::vert, 1, {10, 36}},
        {Dist::vert, 9, {10, 44}},
    };
    for (const auto& c : cases) {
        TestImage img;
        img.set(c.dist, 8, 3, {{0, 0}, {1, 2}});
        array<int, 2> pos{-1, -1};
        EXPECT_EQ(img.getVerPos(pos.data(), c.ver), pos.data());
        EXPECT_EQ(pos, c.expected) << "dist " << static_cast<int>(c.dist) << " ver " << c.ver;
    }
}

}  // namespace ara::GLBaseUnitTest::NodeImageBaseTest
