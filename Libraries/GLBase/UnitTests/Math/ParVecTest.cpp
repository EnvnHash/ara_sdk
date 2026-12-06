#include "GLBaseUnitTestCommon.h"
#include <Asset/ParVec.h>

namespace ara::GLBaseUnitTest::ParVecTest {

TEST(ParVecTest, Accessors) {
    ParVec p;
    p.assign({"text", "42", "-3.5", "abc", "7xyz"});

    EXPECT_EQ(p.getParCount(), 5);
    EXPECT_EQ(p.n(), 5);
    EXPECT_TRUE(p.validIndex(4));
    EXPECT_FALSE(p.validIndex(5));

    EXPECT_EQ(p.getPar(0), "text");
    EXPECT_EQ(p(0), "text");
    EXPECT_EQ(p.s(0), "text");
    EXPECT_EQ(p.getPar(9, "def"), "def");
    EXPECT_EQ(p(9), "");
    EXPECT_EQ(p.s(9), "");

    EXPECT_EQ(p.getIntPar(1, -1), 42);
    EXPECT_EQ(p.i(1), 42);
    EXPECT_EQ(p.i(4), 7);  // stoi parses the leading number
    EXPECT_FLOAT_EQ(p.getFloatPar(2, 0.f), -3.5f);
    EXPECT_FLOAT_EQ(p.f(2), -3.5f);
    EXPECT_FLOAT_EQ(p.f(1), 42.f);
}

TEST(ParVecTest, DefaultsOnInvalidIndexOrConversionFailure) {
    ParVec p;
    p.assign({"abc"});
    for (const size_t idx : {size_t{0}, size_t{1}}) {  // 0: not a number, 1: out of range
        EXPECT_EQ(p.getIntPar(idx, -7), -7);
        EXPECT_EQ(p.i(idx, -7), -7);
        EXPECT_EQ(p.i(idx), 0);
        EXPECT_FLOAT_EQ(p.getFloatPar(idx, 1.5f), 1.5f);
        EXPECT_FLOAT_EQ(p.f(idx, 1.5f), 1.5f);
        EXPECT_FLOAT_EQ(p.f(idx), 0.f);
    }
    ParVec empty;
    EXPECT_EQ(empty.n(), 0);
    EXPECT_EQ(empty.getPar(0), "");
}

}  // namespace ara::GLBaseUnitTest::ParVecTest
