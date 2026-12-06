#include "AssetTestCommon.h"

using namespace std;

namespace ara::GLBaseUnitTest::ResSrcFileTest {

using namespace AssetTest;

static vector<uint8_t> bytes(const string& s) { return {s.begin(), s.end()}; }

static vector<string> childNames(const ResNode* n) {
    vector<string> v;
    for (const auto& c : n->m_children) {
        v.emplace_back(c->getName());
    }
    return v;
}

TEST(ResSrcFileTest, ExtractsLinesWithMixedLineEndings) {
    ResNode root("root", nullptr);
    SrcFile src(nullptr);
    auto    vp = bytes("a:1\r\nb:2\nc:3\rd:4");
    ASSERT_TRUE(src.process(&root, vp));

    ASSERT_EQ(src.m_line.size(), 4u);
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(src.m_line[i].index, i);
        EXPECT_EQ(src.m_line[i].str, string(1, static_cast<char>('a' + i)) + ":" + to_string(i + 1));
    }
    EXPECT_EQ(childNames(&root), (vector<string>{"a", "b", "c", "d"}));
}

// skipNewline() treats "\n\n" like "\r\n", so empty lines are swallowed and all following line indices are off
TEST(ResSrcFileTest, DISABLED_EmptyLinesKeepLineNumbers) {
    ResNode root("root", nullptr);
    SrcFile src(nullptr);
    auto    vp = bytes("a:1\n\nb:2\n");
    ASSERT_TRUE(src.process(&root, vp));
    ASSERT_NE(root.findNode("b"), nullptr);
    EXPECT_EQ(root.findNode("b")->srcLineIndex, 2);
}

TEST(ResSrcFileTest, EmptyInput) {
    bool       ok = false;
    const auto root = parseRes("", &ok);
    EXPECT_TRUE(ok);
    EXPECT_TRUE(root->m_children.empty());
}

TEST(ResSrcFileTest, GroupsValuesAndFlags) {
    const auto root = parseRes(R"(# leading comment
   # indented comment
group {
    key:value
    quoted:"hello world"
    spaced :  12px
    flag
    img
    bold
    italic
    20px
    child { inner:1 }
}
two{a:1 b:2}
)");

    EXPECT_EQ(childNames(root.get()), (vector<string>{"group", "two"}));
    const auto group = root->findNode("group");
    ASSERT_NE(group, nullptr);
    EXPECT_EQ(childNames(group),
              (vector<string>{"key", "quoted", "spaced", "flag", "img", "bold", "italic", "20px", "child"}));

    const vector<pair<string, string>> values{
        {"group.key", "value"}, {"group.quoted", "hello world"}, {"group.spaced", "12px"},
        {"group.child.inner", "1"}, {"two.a", "1"}, {"two.b", "2"}};
    for (const auto& [path, val] : values) {
        ASSERT_NE(root->findNode(path), nullptr) << path;
        EXPECT_EQ(root->findNode(path)->getRawValue(), val) << path;
    }

    // bare names are references to other styles, except type indicators and numeric like names
    EXPECT_TRUE(group->getByName("flag")->isReference());
    for (const auto& name : {"img", "bold", "italic", "20px", "key", "child"}) {
        EXPECT_FALSE(group->getByName(name)->isReference()) << name;
    }

    // source line indices
    EXPECT_EQ(group->srcLineIndex, 2);
    EXPECT_EQ(root->findNode("group.key")->srcLineIndex, 3);
    EXPECT_EQ(root->findNode("two.b")->srcLineIndex, 13);
}

TEST(ResSrcFileTest, InlineComment) {
    const auto root = parseRes("width: 401px  # comment text\nheight:3\n");
    EXPECT_EQ(childNames(root.get()), (vector<string>{"width", "height"}));
    EXPECT_EQ(root->findNode("width")->getRawValue(), "401px");
}

// an inline comment without a space after '#' is parsed as a flag/reference node named "#comment"
TEST(ResSrcFileTest, DISABLED_InlineCommentWithoutSpace) {
    const auto root = parseRes("width: 401px #comment\nheight:3\n");
    EXPECT_EQ(childNames(root.get()), (vector<string>{"width", "height"}));
}

TEST(ResSrcFileTest, Functions) {
    const auto root = parseRes(R"(
c:rgba(1, 2,
       3,
       4)
q:f("a b", c)
e:f(,x)
)");
    struct Case { string name, func; vector<string> pars; };
    for (const auto& c : vector<Case>{{"c", "rgba", {"1", "2", "3", "4"}},
                                      {"q", "f", {"a b", "c"}},
                                      {"e", "f", {"", "x"}}}) {
        const auto nd = root->findNode(c.name);
        ASSERT_NE(nd, nullptr) << c.name;
        EXPECT_TRUE(nd->hasFunc());
        EXPECT_TRUE(nd->isFunc(c.func)) << c.name;
        EXPECT_EQ(static_cast<vector<string>>(nd->m_par), c.pars) << c.name;
    }
}

// an empty parameter list "g()" results in one empty parameter
TEST(ResSrcFileTest, DISABLED_EmptyFunctionHasNoParameters) {
    const auto root = parseRes("n:g()\n");
    ASSERT_NE(root->findNode("n"), nullptr);
    EXPECT_TRUE(root->findNode("n")->isFunc("g"));
    EXPECT_EQ(root->findNode("n")->getParCount(), 0);
}

TEST(ResSrcFileTest, RawText) {
    const auto root = parseRes("single:!<[[a:b{c}(d)]]>\nmulti:!<[[line 1\nline 2]]>\nafter:1\n");
    EXPECT_EQ(root->findNode("single")->getRawValue(), "a:b{c}(d)");
    EXPECT_EQ(root->findNode("multi")->getRawValue(), "line 1\r\nline 2");
    ASSERT_NE(root->findNode("after"), nullptr);
    EXPECT_EQ(root->findNode("after")->getRawValue(), "1");
}

TEST(ResSrcFileTest, TooManyClosingBrackets) {
    bool ok = true;
    parseRes("a { b:1 }\n}\n", &ok);
    EXPECT_FALSE(ok);
}

// a missing closing bracket is logged as error, but process() still reports success
TEST(ResSrcFileTest, DISABLED_MissingClosingBracketFails) {
    bool ok = true;
    parseRes("a { b:1\n", &ok);
    EXPECT_FALSE(ok);
}

// processRawText() dereferences m_line.end() when the closing "]]>" is missing (undefined behaviour, may pass by luck)
TEST(ResSrcFileTest, DISABLED_UnterminatedRawTextFails) {
    bool ok = true;
    parseRes("t:!<[[never closed\n", &ok);
    EXPECT_FALSE(ok);
}

TEST(ResSrcFileTest, ClearSpaces) {
    for (const auto& [in, out] : vector<pair<string, string>>{{"  \t abc ", "abc "}, {"abc", "abc"}, {" \r\n", ""}}) {
        EXPECT_STREQ(SrcFile::clearSpaces(in.c_str()), out.c_str());
    }
}

TEST(ResSrcFileTest, SrcLine) {
    struct Case { string str; bool empty, comment; };
    for (const auto& c : vector<Case>{{"", true, false}, {" \t ", true, false}, {"  # c", false, true},
                                      {"a # c", false, false}, {"#", false, true}}) {
        SrcLine l{0, c.str};
        EXPECT_EQ(l.isEmpty(), c.empty) << "'" << c.str << "'";
        EXPECT_EQ(l.isComment(), c.comment) << "'" << c.str << "'";
    }
}

}  // namespace ara::GLBaseUnitTest::ResSrcFileTest
