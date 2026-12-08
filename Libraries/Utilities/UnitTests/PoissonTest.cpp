//
// Created by sven on 17-06-25.
//
#ifndef __ANDROID__

#include <UtilityUnitTestCommon.h>
#include <PoissonGenerator.h>
#include <ImageIO/FreeImageHandler.h>

using namespace std;
using namespace glm;

namespace hfc::UnitTests::PoissonTest {

static void measureLimitsAndMedium2(const std::vector<PoissonGenerator::Point>& points) {
    std::array limits {vec2{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()},
                               vec2{std::numeric_limits<float>::min(), std::numeric_limits<float>::min()}};

    vec2 medPos = {};
    size_t validPosCntr = 0;

    for (auto &it : points) {
        if (it.x < limits[0].x) {
            limits[0].x = it.x;
        }
        if (it.y < limits[0].y) {
            limits[0].y = it.y;
        }

        if (it.x > limits[1].x) {
            limits[1].x = it.x;
        }
        if (it.y > limits[1].y) {
            limits[1].y = it.y;
        }

        medPos += vec2{ it.x, it.y };
        validPosCntr++;
    }

    EXPECT_LT(limits[0].x, 0.0013f);
    EXPECT_LT(limits[0].y, 0.0013f);
    EXPECT_GT(limits[1].x, 0.99f);
    EXPECT_GT(limits[1].y, 0.99f);

    medPos /= vec2{ validPosCntr, validPosCntr };
    EXPECT_NEAR(medPos.x, 0.5f, 0.01f);
    EXPECT_NEAR(medPos.y, 0.5f, 0.01f);
}

static void checkRadius(std::vector<PoissonGenerator::Point>& randPoints, float minDist, float aspect) {
    bool foundLessThanRadius = false;
    for (auto &it : randPoints) {
        if (ranges::any_of(randPoints, [it, minDist, aspect](auto& item){
                const auto dist = glm::distance(vec2(item.x, item.y / aspect), vec2(it.x, it.y / aspect));
                return dist != 0.f && dist < minDist;
            })) {
            foundLessThanRadius = true;
            break;
        }
    }

    EXPECT_FALSE(foundLessThanRadius);
}

TEST(PoissonTest, DistribTest) {
    constexpr int numPoints = 100000;
    constexpr float minDist = 0.01f;
    const auto randPoints = PoissonGenerator::generatePoissonPoints(numPoints, false, 30, minDist);
    measureLimitsAndMedium2(randPoints);
}

TEST(PoissonTest, CheckRad) {
    for (const auto minDist : { 0.005f, 0.01f, 0.1f, 0.2f }) {
        constexpr int numPoints = 10000;
        auto randPoints = PoissonGenerator::generatePoissonPoints(numPoints, false, 30, minDist);
        checkRadius(randPoints, minDist, 1.f);
    }
}

TEST(PoissonTest, CheckRectangle) {
    constexpr int numPoints = 100000;
    constexpr float minDist = 0.01f;
    constexpr float aspect = 2.24f;
    auto randPoints = PoissonGenerator::generatePoissonPoints(numPoints, false, 30, minDist, aspect);
    measureLimitsAndMedium2(randPoints);
    checkRadius(randPoints, minDist, aspect);
}

/// exact number of points which have a neighbour closer than the minimal distance. Same metric as the generator:
/// euclidean for aspect 1, otherwise box shaped (|dx| < minDist && |dy| < minDist * aspect). O(n) via a spatial hash.
static size_t countViolations(const std::vector<PoissonGenerator::Point>& pts, const float minDist, const float aspect) {
    const float bucket = std::max(minDist, minDist * aspect);
    const int   n = static_cast<int>(std::ceil(1.f / bucket)) + 1;
    auto cellOf = [&](const PoissonGenerator::Point& p) {
        return ivec2{ std::clamp(static_cast<int>(p.x / bucket), 0, n - 1), std::clamp(static_cast<int>(p.y / bucket), 0, n - 1) };
    };

    std::vector<std::vector<size_t>> buckets(static_cast<size_t>(n) * n);
    for (size_t i = 0; i < pts.size(); ++i) {
        const auto c = cellOf(pts[i]);
        buckets[static_cast<size_t>(c.y) * n + c.x].emplace_back(i);
    }

    size_t violations = 0;
    for (size_t i = 0; i < pts.size(); ++i) {
        const auto c = cellOf(pts[i]);
        bool found = false;
        for (int y = std::max(c.y - 1, 0); y <= std::min(c.y + 1, n - 1) && !found; ++y) {
            for (int x = std::max(c.x - 1, 0); x <= std::min(c.x + 1, n - 1) && !found; ++x) {
                for (const auto j : buckets[static_cast<size_t>(y) * n + x]) {
                    const float dx = std::abs(pts[i].x - pts[j].x);
                    const float dy = std::abs(pts[i].y - pts[j].y);
                    if (j != i && (aspect == 1.f ? dx * dx + dy * dy < minDist * minDist : dx < minDist && dy < minDist * aspect)) {
                        found = true;
                        break;
                    }
                }
            }
        }
        violations += found;
    }
    return violations;
}

TEST(PoissonTest, NoMinDistViolations) {
    constexpr uint32_t numPoints = 1000000; // high enough to never be the limit
    constexpr float    minDist = 0.005f;
    for (const auto aspect : { 0.5f, 1.f, 2.24f, 5.f }) {
        for (const bool isCircle : { false, true }) {
            const auto par = PoissonGenerator::generatePoissonPoints(numPoints, isCircle, 30, minDist, aspect);
            const auto seq = PoissonGenerator::generatePoissonPointsSequential(numPoints, isCircle, 30, minDist, aspect);
            ASSERT_FALSE(par.empty());
            ASSERT_FALSE(seq.empty());
            EXPECT_EQ(countViolations(par, minDist, aspect), 0u) << "parallel, aspect " << aspect << " circle " << isCircle;
            EXPECT_EQ(countViolations(seq, minDist, aspect), 0u) << "sequential, aspect " << aspect << " circle " << isCircle;
            for (const auto& p : par) {
                ASSERT_TRUE(isCircle ? p.isInCircle() : p.isInRectangle());
            }
        }
    }
}

TEST(PoissonTest, ParallelFillsAsDenseAsSequential) {
    // the tiled version must not leave gaps at the tile borders
    for (const auto aspect : { 1.f, 2.24f }) {
        const auto par = PoissonGenerator::generatePoissonPoints(1000000, false, 30, 0.004f, aspect, 1u);
        const auto seq = PoissonGenerator::generatePoissonPointsSequential(1000000, false, 30, 0.004f, aspect, 1u);
        EXPECT_NEAR(static_cast<double>(par.size()) / static_cast<double>(seq.size()), 1.0, 0.03) << "aspect " << aspect;
    }
}

TEST(PoissonTest, SeedIsDeterministic) {
    auto equal = [](const auto& a, const auto& b) {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const auto& p, const auto& q) { return p.x == q.x && p.y == q.y; });
    };
    EXPECT_TRUE(equal(PoissonGenerator::generatePoissonPoints(20000, false, 30, 0.01f, 2.24f, 42u),
                      PoissonGenerator::generatePoissonPoints(20000, false, 30, 0.01f, 2.24f, 42u)));
    EXPECT_TRUE(equal(PoissonGenerator::generatePoissonPointsSequential(20000, false, 30, 0.01f, 2.24f, 42u),
                      PoissonGenerator::generatePoissonPointsSequential(20000, false, 30, 0.01f, 2.24f, 42u)));
    EXPECT_FALSE(equal(PoissonGenerator::generatePoissonPoints(20000, false, 30, 0.01f, 2.24f, 42u),
                       PoissonGenerator::generatePoissonPoints(20000, false, 30, 0.01f, 2.24f, 43u)));
}

TEST(PoissonTest, ParallelLimitKeepsCoverage) {
    // far more points fit than requested: result is capped and still spread over the whole square
    constexpr uint32_t numPoints = 10000;
    const auto pts = PoissonGenerator::generatePoissonPoints(numPoints, false, 30, 0.001f);
    EXPECT_EQ(pts.size(), static_cast<size_t>(0.785398163397448309616 * numPoints));
    EXPECT_EQ(countViolations(pts, 0.001f, 1.f), 0u);
    measureLimitsAndMedium2(pts);

    const auto seq = PoissonGenerator::generatePoissonPointsSequential(numPoints, false, 30, 0.001f);
    EXPECT_EQ(seq.size(), static_cast<size_t>(0.785398163397448309616 * numPoints));
}

}
#endif
