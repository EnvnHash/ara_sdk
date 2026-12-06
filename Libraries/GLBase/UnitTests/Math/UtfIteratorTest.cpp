#include "GLBaseUnitTestCommon.h"
#include <Utils/Typo/UtfIterator.h>

namespace ara::GLBaseUnitTest::UtfIteratorTest {

static std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out;
    for (UtfIterator it(s.begin()), end(s.end()); it != end; ++it) {
        out.emplace_back(*it);
    }
    return out;
}

TEST(UtfIteratorTest, SplitsIntoCodepoints) {
    // 1, 2, 3 and 4 byte sequences
    const std::string s = "a\xC3\xA4\xE2\x82\xAC\xF0\x9F\x98\x80z";
    EXPECT_EQ(split(s), (std::vector<std::string>{"a", "\xC3\xA4", "\xE2\x82\xAC", "\xF0\x9F\x98\x80", "z"}));

    UtfIterator it(s.begin());
    std::vector<size_t> lens;
    for (UtfIterator end(s.end()); it != end; ++it) {
        lens.push_back(it.cplen);
    }
    EXPECT_EQ(lens, (std::vector<size_t>{1, 2, 3, 4, 1}));
}

TEST(UtfIteratorTest, AsciiAndEmpty) {
    EXPECT_EQ(split("abc"), (std::vector<std::string>{"a", "b", "c"}));
    EXPECT_TRUE(split("").empty());
}

TEST(UtfIteratorTest, ContinuationByteIsSingleUnit) {
    // a stray continuation byte (10xxxxxx) is treated as a 1 byte unit
    EXPECT_EQ(split("\x80" "a"), (std::vector<std::string>{"\x80", "a"}));
}

}  // namespace ara::GLBaseUnitTest::UtfIteratorTest
