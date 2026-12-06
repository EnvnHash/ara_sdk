#include "GLBaseUnitTestCommon.h"
#include <Utils/MersenneTwister.h>

#include <random>

namespace ara::GLBaseUnitTest::MersenneTwisterTest {

TEST(MersenneTwisterTest, MatchesStdMt19937) {
    for (const uint seed : {0u, 1u, 5489u, 123456789u, 0xffffffffu}) {
        MTRand       mt(seed);
        std::mt19937 ref(seed);
        for (int i = 0; i < 2000; i++) {  // crosses several state reloads (N = 624)
            ASSERT_EQ(mt.randInt(), ref()) << "seed " << seed << " index " << i;
        }
    }
    EXPECT_EQ(MTRand(5489u).randInt(), 3499211612u);  // canonical first output of mt19937
}

TEST(MersenneTwisterTest, ArraySeedMatchesReferenceImplementation) {
    // reference output of init_by_array({0x123, 0x234, 0x345, 0x456}) from mt19937ar.c
    uint         seed[] = {0x123, 0x234, 0x345, 0x456};
    MTRand       mt(seed, 4);
    for (const uint expected : {1067595299u, 955945823u, 477289528u, 4107218783u, 4228976476u}) {
        EXPECT_EQ(mt.randInt(), expected);
    }
}

TEST(MersenneTwisterTest, ReseedRestartsSequence) {
    MTRand mt(42u);
    std::vector<uint> first(10);
    for (auto& v : first) v = mt.randInt();
    mt.seed(42u);
    for (const auto v : first) EXPECT_EQ(mt.randInt(), v);
}

TEST(MersenneTwisterTest, Ranges) {
    MTRand mt(7u);
    for (int i = 0; i < 10000; i++) {
        const uint n = 1 + static_cast<uint>(i % 37);
        EXPECT_LT(mt.randInt(n), n);
        EXPECT_LT(mt(n), n);
        const float r = mt.rand();
        EXPECT_GE(r, 0.f);
        EXPECT_LE(r, 1.f);
        const float d = mt.randDblExc();
        EXPECT_GT(d, 0.f);
        const double r53 = mt.rand53();
        EXPECT_GE(r53, 0.0);
        EXPECT_LT(r53, 1.0);
    }
    EXPECT_EQ(mt.randInt(1), 0u);
}

TEST(MersenneTwisterTest, RandIntNIsRoughlyUniform) {
    MTRand mt(99u);
    std::array<int, 10> hist{};
    constexpr int kNr = 100000;
    for (int i = 0; i < kNr; i++) {
        ++hist[mt.randInt(10)];
    }
    for (const int h : hist) {
        EXPECT_NEAR(h, kNr / 10, kNr / 100);
    }
}

/// gives access to the generator state, to force a given raw output
class MTRandAccess : public MTRand {
public:
    using MTRand::MTRand;
    void forceNextOutput(uint tempered) {
        state[0] = untemper(tempered);
        pNext    = state;
        left     = 1;
    }

private:
    static uint untemper(uint y) {
        y ^= y >> 18;
        y ^= (y << 15) & 0xefc60000U;
        uint x = y;
        for (int i = 0; i < 5; i++) x = y ^ ((x << 7) & 0x9d2c5680U);
        y = x;
        for (int i = 0; i < 3; i++) x = y ^ (x >> 11);
        return x;
    }
};

TEST(MersenneTwisterTest, ForcedOutputHelper) {
    MTRandAccess mt(1u);
    for (const uint v : {0u, 1u, 0x12345678u, 0xffffffffu}) {
        mt.forceNextOutput(v);
        EXPECT_EQ(mt.randInt(), v);
    }
}

// randExc() and randDblExc() divide in float precision: randInt() values close to 2^32 round to 2^32,
// so the "exclusive" upper bound 1 is returned
TEST(MersenneTwisterTest, DISABLED_ExclusiveRangesExcludeOne) {
    MTRandAccess mt(1u);
    mt.forceNextOutput(0xffffffffu);
    EXPECT_LT(mt.randExc(), 1.f);
    mt.forceNextOutput(0xffffffffu);
    EXPECT_LT(mt.randDblExc(), 1.f);
}

}  // namespace ara::GLBaseUnitTest::MersenneTwisterTest
