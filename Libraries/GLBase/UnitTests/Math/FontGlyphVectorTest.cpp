#include "GLBaseUnitTestCommon.h"
#include <Utils/Typo/Font.h>
#include <Utils/Typo/FontGlyphVector.h>

namespace ara::GLBaseUnitTest::FontGlyphVectorTest {

using namespace glm;

TEST(FontGlyphVectorTest, Codepoint) {
    const std::vector<std::pair<std::string, int>> cases{
        {"A", 'A'},
        {"\x7f", 0x7f},
        {"\xC3\xA4", 0xE4},                // ä
        {"\xE2\x82\xAC", 0x20AC},          // €
        {"\xF0\x9F\x98\x80", 0x1F600},     // 😀
        {"Ab", 'A'},                       // only the first codepoint is decoded
        {"", -1},
        {"\xC3", -1},                      // truncated sequences
        {"\xE2\x82", -1},
        {"\xF0\x9F\x98", -1},
        {"\xED\xA0\x80", -1},              // UTF-16 surrogate range
        {"\xF8\x80\x80\x80", -1},          // invalid lead byte
    };
    for (const auto& [s, cp] : cases) {
        EXPECT_EQ(FontGlyphVector::codepoint(s), cp) << "string length " << s.size();
    }
}

// Fontdglyph::getRightLimit adds size.y instead of size.x to pos.x
TEST(FontGlyphVectorTest, DISABLED_DGlyphRightLimit) {
    const Fontdglyph g{.pos = {10.f, 0.f}, .size = {5.f, 20.f}, .pixRatio = 2.f};
    EXPECT_FLOAT_EQ(g.getRightLimit(), 7.5f);
}

TEST(FontGlyphVectorTest, ProcessWithoutFont) {
    FontGlyphVector v;
    EXPECT_FALSE(v.process(nullptr, {100, 100}, {}, align::left, "abc", false));
    EXPECT_EQ(v.size(), 0u);
    Font empty;
    EXPECT_FALSE(v.process(&empty, {100, 100}, {}, align::left, "abc", false));
    EXPECT_EQ(v.size(), 0u);
    EXPECT_EQ(v.getPixSize(), vec2{0.f});
}

class FontGlyphVectorGLTest : public GLBaseTest {
protected:
    void SetUp() override {
        ASSERT_NO_FATAL_FAILURE(createWindow(ivec2{64, 64}));
        ASSERT_TRUE(m_font.create(testData("OpenSans-Light.ttf").string(), 20, 1.f));
    }

    FontGlyphVector process(const std::string& s, vec2 size = {1000.f, 200.f}, align a = align::left, bool wrap = false,
                            bool expectOverflow = false) {
        FontGlyphVector v;
        EXPECT_EQ(v.process(&m_font, size, {}, a, s, wrap), expectOverflow);
        return v;
    }

    Font m_font;
};

TEST_F(FontGlyphVectorGLTest, SingleLine) {
    const std::string s = "Hello World";
    auto              v = process(s);

    ASSERT_EQ(v.size(), s.size());
    ASSERT_EQ(v.getFontLines().size(), 1u);
    for (size_t i = 0; i < s.size(); i++) {
        EXPECT_EQ(v[i].characterIdx, static_cast<int>(i));
        EXPECT_EQ(v[i].charAsCodepoint, static_cast<unsigned>(s[i]));
        ASSERT_NE(v[i].glyphPtr, nullptr);
        EXPECT_EQ(v[i].glyphPtr, m_font.getGlyph(s[i]));
        if (i) {
            // pen advances by the glyph's xadv, positions include the glyph's x offset
            const float penPrev = v[i - 1].pos.x - v[i - 1].glyphPtr->off[0].x;
            EXPECT_NEAR(v[i].pos.x - v[i].glyphPtr->off[0].x, penPrev + v[i - 1].glyphPtr->xadv, 1e-3f);
        }
    }

    const auto& line = v.getFontLines(0);
    EXPECT_EQ(line.characterIdx[0], 0);
    EXPECT_EQ(line.characterIdx[1], static_cast<int>(s.size()) - 1);
    const vec2 pix = v.getPixSize();
    EXPECT_NEAR(pix.x, line.width, 1e-3f);
    EXPECT_NEAR(pix.y, m_font.getPixAscent() - m_font.getPixDescent(), 1e-3f);
    EXPECT_GT(pix.x, 50.f);

    EXPECT_EQ(v.getLineIndexByCharIndex(5), 0);
    EXPECT_EQ(v.getLineIndexByCharIndex(100), -1);
    EXPECT_EQ(v.jumpToBeginOfLine(7), 0);
    EXPECT_EQ(v.jumpToEndOfLine(3), 10);
    EXPECT_EQ(v.jumpToEndOfLine(100), 100);  // not found -> unchanged
    EXPECT_EQ(v.findByCharIndex(4).charAsCodepoint, static_cast<unsigned>('o'));
    EXPECT_EQ(v.findByCharIndex(99).glyphPtr, nullptr);

    const auto [caretPos, caretSize] = v.getCaretPosAndSize(4);
    EXPECT_FLOAT_EQ(caretPos.x, v[4].pos.x);
    EXPECT_FLOAT_EQ(caretSize.x, v[4].glyphPtr->xadv);
}

TEST_F(FontGlyphVectorGLTest, NewLines) {
    const std::string s = "ab\ncd\nef";
    auto              v = process(s);
    ASSERT_EQ(v.getFontLines().size(), 3u);
    const std::vector<std::pair<int, int>> charToLine{{0, 0}, {1, 0}, {3, 1}, {4, 1}, {6, 2}, {7, 2}};
    for (const auto& [ch, line] : charToLine) {
        EXPECT_EQ(v.getLineIndexByCharIndex(ch), line) << ch;
    }
    // lines are stacked by the line height
    const float lh = m_font.getPixHeightHwp();
    EXPECT_NEAR(v.getFontLines(1).y - v.getFontLines(0).y, lh, 1e-3f);
    EXPECT_NEAR(v.getFontLines(2).y - v.getFontLines(1).y, lh, 1e-3f);
    EXPECT_EQ(v.jumpToBeginOfLine(4), 3);
    EXPECT_NEAR(v.getPixSize().y, 2.f * lh + m_font.getPixAscent() - m_font.getPixDescent(), 1e-3f);
}

TEST_F(FontGlyphVectorGLTest, WordWrap) {
    const std::string s = "aaaa bbbb cccc";
    // a width that fits "aaaa b" but not "aaaa bb"
    auto        ref   = process(s);
    const float width = ref.getGlyphs()[6].pos.x;

    auto v = process(s, {width, 200.f}, align::left, true);
    ASSERT_EQ(v.getFontLines().size(), 3u);
    for (size_t l = 0; l < 3; l++) {
        const auto& line = v.getFontLines(l);
        ASSERT_NE(line.ptr[0], nullptr);
        EXPECT_EQ(line.ptr[0]->charAsCodepoint, static_cast<unsigned>("abc"[l])) << l;
        EXPECT_FLOAT_EQ(line.ptr[0]->pos.x, line.ptr[0]->glyphPtr->off[0].x);  // each line restarts at pen x = 0
    }
    EXPECT_EQ(v.getLineIndexByCharIndex(7), 1);
    EXPECT_EQ(v.getLineIndexByCharIndex(12), 2);

    // without word wrap the text stays on one line and overflows
    auto noWrap = process(s, {width, 200.f}, align::left, false, true);
    EXPECT_EQ(noWrap.getFontLines().size(), 1u);
    EXPECT_GE(noWrap.getFontLines(0).maxCharIdx, 0);
}

TEST_F(FontGlyphVectorGLTest, Alignment) {
    const std::string s     = "Hello";
    const float       width = 300.f;
    auto              left  = process(s, {width, 100.f}, align::left);
    const float       lw    = left.getFontLines().front().width;
    ASSERT_GT(lw, 0.f);

    for (const auto& [a, shift] : std::vector<std::pair<align, float>>{{align::right, width - lw},
                                                                       {align::center, (width - lw) * 0.5f}}) {
        auto v = process(s, {width, 100.f}, a);
        ASSERT_EQ(v.size(), left.size());
        for (size_t i = 0; i < v.size(); i++) {
            EXPECT_NEAR(v[i].pos.x, left.getGlyphs()[i].pos.x + shift, 1e-3f) << i;
        }
    }
}

TEST_F(FontGlyphVectorGLTest, TabAdvancesToNextTabStop) {
    auto v = process("a\tb");
    ASSERT_EQ(v.size(), 3u);
    EXPECT_FLOAT_EQ(v[2].pos.x - v[2].glyphPtr->off[0].x, 100.f);  // default tab size 100
}

TEST_F(FontGlyphVectorGLTest, TextColors) {
    FontGlyphVector v;
    v.addTextColor({0, 1}, vec4{1, 0, 0, 1});
    v.addTextColor({2, 10}, vec4{0, 0, 1, 1});
    EXPECT_FALSE(v.process(&m_font, {1000, 100}, {}, align::left, "abcd", false));
    ASSERT_EQ(v.size(), 4u);
    for (size_t i = 0; i < 4; i++) {
        ASSERT_NE(v[i].color, nullptr);
        EXPECT_EQ(*v[i].color, i < 2 ? (vec4{1, 0, 0, 1}) : (vec4{0, 0, 1, 1})) << i;
    }
    EXPECT_EQ(v.getLastTextColor().second, (vec4{0, 0, 1, 1}));
    v.clearTextColors();
    EXPECT_TRUE(v.getTextColors().empty());
}

// jumpToLine never advances its glyph pointer in the closest-glyph search loop -> endless loop
TEST_F(FontGlyphVectorGLTest, DISABLED_JumpToLine) {
    auto v = process("abc\ndef");
    EXPECT_EQ(v.jumpToLine(1, 1), 5);
    EXPECT_EQ(v.jumpToLine(5, -1), 1);
}

}  // namespace ara::GLBaseUnitTest::FontGlyphVectorTest
