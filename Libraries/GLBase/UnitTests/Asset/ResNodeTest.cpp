#include "AssetTestCommon.h"

using namespace std;

namespace ara::GLBaseUnitTest::ResNodeTest {

using namespace AssetTest;

static const string kTree = R"(
a {
    b {
        c:1
        w:12px
        h:50%
        num:7
        ref:a.b.w
        text:hello
        list:1,2.5,3
        semi:x;y;z
        int:42
        bad:abc
        f:1.5px
    }
}
)";

TEST(ResNodeTest, AddSetsParentAndAssetManager) {
    int  dummy = 0;
    auto am    = reinterpret_cast<AssetManager*>(&dummy);  // only used as pointer value

    ResNode root("root", nullptr);
    root.setAssetManager(am);
    EXPECT_EQ(root.add(nullptr), nullptr);

    const auto a = root.add(make_unique<ResNode>("a", nullptr));
    const auto b = a->add(make_unique<ResNode>("b", nullptr));
    EXPECT_EQ(a->getParent(), &root);
    EXPECT_EQ(b->getParent(), a);
    EXPECT_EQ(b->getAssetManager(), am);
    EXPECT_EQ(b->getRoot(), &root);
    EXPECT_EQ(root.getRoot(), &root);
    EXPECT_EQ(b->getPath(), "a.b");
    EXPECT_EQ(root.getPath(), "");
}

TEST(ResNodeTest, FindNode) {
    const auto root = parseRes(kTree);
    const auto b    = root->findNode("a.b");
    ASSERT_NE(b, nullptr);
    EXPECT_EQ(b->getName(), "b");

    for (const auto& missing : {"", "x", "a.x", "a.b.c.d", "b", "a..b"}) {
        EXPECT_EQ(root->findNode(missing), nullptr) << missing;
        EXPECT_FALSE(root->has(missing)) << missing;
    }

    EXPECT_EQ(b->findNode("c"), root->findNode("a.b.c"));
    EXPECT_EQ(b->findNode("a.b.c"), nullptr);  // relative to b
    EXPECT_EQ(b->findNodeFromRoot("a.b.c"), root->findNode("a.b.c"));
    EXPECT_EQ(b->findNodeFromNode("b.c", root->findNode("a")), root->findNode("a.b.c"));
    EXPECT_EQ(root->findNode("a.b"), b);  // repeated lookup (cached) gives the same result
    EXPECT_EQ(root->getByName("a"), root->findNode("a"));
    EXPECT_EQ(root->getByName("a.b"), nullptr);  // only immediate children
}

TEST(ResNodeTest, FindNumericNode) {
    const auto root = parseRes(kTree);
    struct Case { string path; unitType unit; string value; string resolvedName; };
    for (const auto& c : vector<Case>{{"a.b.w", unitType::Pixels, "12", "w"},
                                      {"a.b.h", unitType::Percent, "50", "h"},
                                      {"a.b.num", unitType::Pixels, "7", "num"},
                                      {"a.b.ref", unitType::Pixels, "12", "w"}}) {
        const auto [nd, unit, val] = root->findNumericNode(c.path);
        ASSERT_NE(nd, nullptr) << c.path;
        EXPECT_EQ(nd->getName(), c.resolvedName) << c.path;
        EXPECT_EQ(unit, c.unit) << c.path;
        EXPECT_EQ(val, c.value) << c.path;
    }
    for (const auto& path : {"a.b.text", "a.b.missing"}) {
        EXPECT_EQ(get<0>(root->findNumericNode(path)), nullptr) << path;
    }
}

TEST(ResNodeTest, Values) {
    const auto root = parseRes(kTree);
    const auto b    = root->findNode("a.b");

    EXPECT_EQ(b->getValue("text"), "hello");
    EXPECT_EQ(b->getValue("missing", "def"), "def");

    EXPECT_EQ(b->value<int32_t>("int", -1), 42);
    EXPECT_EQ(b->value<int32_t>("bad", -1), -1);
    EXPECT_EQ(b->value<int32_t>("missing", -1), -1);
    EXPECT_FLOAT_EQ(b->value<float>("f", 0.f), 1.5f);

    EXPECT_EQ(b->valuefv("list"), (vector<float>{1.f, 2.5f, 3.f}));
    EXPECT_EQ(b->valuefv("list", 5, -1.f), (vector<float>{1.f, 2.5f, 3.f, -1.f, -1.f}));
    EXPECT_TRUE(b->valuefv("missing").empty());

    EXPECT_EQ(static_cast<vector<string>>(b->getByName("semi")->splitValue(';')), (vector<string>{"x", "y", "z"}));
    EXPECT_EQ(static_cast<vector<string>>(b->splitNodeValue("list")), (vector<string>{"1", "2.5", "3"}));
    EXPECT_EQ(b->splitNodeValue("missing").getParCount(), 0);

    EXPECT_FALSE(b->isInPixels("missing"));
    EXPECT_FALSE(b->isInPercent("missing"));
    EXPECT_FALSE(b->isInPixels("h"));
    EXPECT_FALSE(b->isInPercent("w"));
}

TEST(ResNodeTest, Flags) {
    const auto root = parseRes("n { bold img sub { x:1 } }\n");
    const auto n    = root->findNode("n");
    EXPECT_TRUE(n->hasFlag("bold"));
    EXPECT_EQ(n->getFlag("img"), n->getByName("img"));
    EXPECT_FALSE(n->hasFlag("sub"));  // group with children is not a flag
    EXPECT_FALSE(n->hasFlag("italic"));
    EXPECT_TRUE(n->getByName("bold")->isFlag("bold"));
    EXPECT_FALSE(n->getByName("bold")->isFlag("img"));
    EXPECT_FALSE(n->isFlag());
}

TEST(ResNodeTest, StyleReferenceInheritsChildren) {
    const auto root = buildRes(R"(
base {
    a:1
    b:2
    col:rgb(255,0,0)
}
derived {
    base
    b:3
}
)");
    const auto d = root->findNode("derived");
    EXPECT_EQ(d->getValue("a"), "1");
    EXPECT_EQ(d->getValue("b"), "3");  // own value wins
    EXPECT_EQ(ranges::count_if(d->m_children, [](auto& c) { return c->getName() == "b"; }), 1);

    // typed nodes are cloned with their type and data
    const auto col = dynamic_cast<AssetColor*>(d->getByName("col"));
    ASSERT_NE(col, nullptr);
    EXPECT_NE(col, root->findNode("base.col"));
    EXPECT_EQ(col->getColorVec4(), glm::vec4(1.f, 0.f, 0.f, 1.f));
    EXPECT_EQ(col->getParent(), d);

    // base is unchanged
    EXPECT_EQ(root->findNode("base.b")->getRawValue(), "2");
}

TEST(ResNodeTest, UnknownReferenceIsIgnored) {
    const auto root = buildRes("n {\n unknownStyle\n a:1\n}\n");
    EXPECT_EQ(root->findNode("n")->m_children.size(), 2u);
}

TEST(ResNodeTest, IsEqualAndCopy) {
    // same node name "n" in different groups, differing in function, parameters or value
    const auto root = parseRes(R"(
g1 { n:rgb(1,2,3) }
g2 { n:rgb(1,2,3) }
g3 { n:rgb(1,2,4) }
g4 { n:rgba(1,2,3) }
g5 { n:rgb(1,2) }
g6 { n:5 }
g7 { n:6 }
)");
    auto n = [&](int i) { return root->findNode("g" + to_string(i) + ".n"); };

    EXPECT_FALSE(n(1)->isEqual(nullptr));
    EXPECT_TRUE(n(1)->isEqual(n(2)));
    EXPECT_FALSE(n(1)->isEqual(root->findNode("g1")));  // different name
    for (const auto& [i, j] : vector<pair<int, int>>{{1, 3}, {1, 4}, {1, 5}, {1, 6}, {6, 7}}) {
        EXPECT_FALSE(n(i)->isEqual(n(j))) << i << " vs " << j;
    }

    ResNode copy("x", nullptr);
    EXPECT_FALSE(copy.copy(nullptr));
    ASSERT_TRUE(copy.copy(n(3)));
    ASSERT_TRUE(copy.copy(n(1)));  // previous parameters are replaced
    EXPECT_EQ(copy.getName(), "n");
    EXPECT_TRUE(copy.isEqual(n(1)));
    ASSERT_TRUE(copy.copy(n(6)));
    EXPECT_TRUE(copy.isEqual(n(6)));
}

TEST(ResNodeTest, GenerateReport) {
    const auto                     root = parseRes("a {\n b { c:1 }\n d:2\n}\n");
    vector<ResNode::e_repitem>     rep;
    EXPECT_TRUE(root->generateReport(rep));
    const vector<pair<string, int>> expected{{"", 0}, {"a", 1}, {"a.b", 2}, {"a.b.c", 3}, {"a.d", 2}};
    ASSERT_EQ(rep.size(), expected.size());
    for (size_t i = 0; i < rep.size(); i++) {
        EXPECT_EQ(rep[i].path, expected[i].first);
        EXPECT_EQ(rep[i].level, expected[i].second);
        EXPECT_EQ(rep[i].node->getPath(), expected[i].first);
    }
}

TEST(ResNodeTest, GrabNodeMovesChildren) {
    auto       root = parseRes("src {\n x:1\n y:2\n}\nv:rgb(1,2,3)\n");
    const auto src  = root->findNode("src");
    ResNode    dst("dst", nullptr);
    EXPECT_TRUE(dst.grabNode(src));
    EXPECT_EQ(dst.m_children.size(), 2u);
    EXPECT_EQ(dst.getByName("x")->getParent(), &dst);
    EXPECT_EQ(dst.getValue("y"), "2");

    ResNode dst2("dst2", nullptr);
    dst2.grabNode(root->findNode("v"));
    EXPECT_TRUE(dst2.isFunc("rgb"));
    EXPECT_EQ(dst2.getParCount(), 3);
    EXPECT_EQ(dst2.getIntPar(2), 3);
    EXPECT_EQ(dst2.getPar(5, "def"), "def");
}

TEST(ResNodeTest, PreprocessCreatesTypedNodes) {
    const auto root = buildRes("c:#fff\nf {font:\"a.ttf\" size:3}\np:12\n");
    EXPECT_NE(dynamic_cast<AssetColor*>(root->findNode("c")), nullptr);
    EXPECT_NE(dynamic_cast<AssetFont*>(root->findNode("f")), nullptr);
    const auto& p = *root->findNode("p");
    EXPECT_EQ(typeid(p), typeid(ResNode));
    EXPECT_EQ(root->findNode("c")->getParent(), root.get());
}

}  // namespace ara::GLBaseUnitTest::ResNodeTest
