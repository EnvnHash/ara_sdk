#include "GLBaseUnitTestCommon.h"
#include <Utils/Median.h>

namespace ara::GLBaseUnitTest::MedianTest {

TEST(MedianTest, UpdateSmoothsExponentially) {
    // medAmt 1 -> each new value is averaged with the previous smoothed value
    Median<float> m(1.f);
    m.update(0.f);
    EXPECT_FLOAT_EQ(m.get(), 0.f);
    m.update(10.f);  // first two values are taken unsmoothed
    EXPECT_FLOAT_EQ(m.get(), 10.f);
    for (const float expected : {15.f, 17.5f, 18.75f}) {
        m.update(20.f);
        EXPECT_FLOAT_EQ(m.get(), expected);
    }
}

TEST(MedianTest, MedAmtWeightsHistory) {
    Median<float> m(3.f, 4);
    m.update(0.f);
    m.update(0.f);
    m.update(8.f);  // (8 + 0 * 3) / 4
    EXPECT_FLOAT_EQ(m.get(), 2.f);
    m.update(8.f);  // (8 + 2 * 3) / 4
    EXPECT_FLOAT_EQ(m.get(), 3.5f);
}

TEST(MedianTest, AddStoresRawValuesInRingBuffer) {
    Median<glm::vec2> m(0.f, 3);
    for (int i = 0; i < 5; i++) {
        m.add(glm::vec2{static_cast<float>(i)});
        EXPECT_EQ(m.get(), glm::vec2{static_cast<float>(i)});
    }
}

// Median::clear() is not tested: it doesn't compile when instantiated (std::fill can't deduce the type of `{}`)

// calcMed() sums into an uninitialized `T tmp;`
TEST(MedianTest, DISABLED_CalcMedAveragesBuffer) {
    Median<float> m(0.f, 4);
    for (const float v : {1.f, 2.f, 3.f, 6.f}) {
        m.add(v);
    }
    m.calcMed();
    EXPECT_FLOAT_EQ(m.getMed(), 3.f);
}

// with bufferSize 1, m_ptr never reaches 2, so the smoothing never gets activated
TEST(MedianTest, DISABLED_UpdateSmoothsWithBufferSizeOne) {
    Median<float> m(1.f, 1);
    for (const float v : {0.f, 10.f, 20.f}) {
        m.update(v);
    }
    EXPECT_FLOAT_EQ(m.get(), 15.f);
}

}  // namespace ara::GLBaseUnitTest::MedianTest
