/**
* \file PoissonGenerator.h
* \brief
*
* Poisson Disk Points Generator
*
* \version 1.6.1
* \date 16/02/2024
* \author Sergey Kosarevsky, 2014-2024
* \author support@linderdaum.com   http://www.linderdaum.com   http://blog.linderdaum.com
*/

/*
  Usage example:

     #include "PoissonGenerator.h"
     ...
     const auto Points = PoissonGenerator::generatePoissonPoints( NumPoints );           // multithreaded
     const auto Points = PoissonGenerator::generatePoissonPointsSequential( NumPoints ); // single threaded
     ...
     const auto Points = PoissonGenerator::generateVogelPoints( NumPoints );
*/

// Fast Poisson Disk Sampling in Arbitrary Dimensions
// http://people.cs.ubc.ca/~rbridson/docs/bridson-siggraph07-poissondisk.pdf

// Implementation based on http://devmag.org.za/2009/05/03/poisson-disk-sampling/

/* Versions history:
*		ara     Dec  8, 2026    generatePoissonPoints() is multithreaded (tiled, phase parallel), the single threaded
*		                        version is generatePoissonPointsSequential(). Fixed points violating the minimal distance
*		                        for aspectRatio < 1 and missed neighbours for aspectRatio > ~3.5. Optional seed.
*		                        ~4.5x faster single threaded (smaller neighbourhood search, flat grid, O(1) pop)
*		1.6.1   Feb 16, 2024    Reformatted using .clang-format
*		1.6     May 29, 2023    Added generateHammersleyPoints() to generate Hammersley points
*		1.5     Mar 26, 2022    Added generateJitteredGridPoints() to generate jittered grid points
*		1.4.1   Dec 12, 2021		Replaced default Mersenne Twister and <random> with fast and lightweight LCG
*		1.4     Dec  5, 2021		Added generateVogelPoints() to generate Vogel disk points
*		1.3     Mar 14, 2021		Bugfixes: number of points in the !isCircle mode, incorrect loop boundaries
*		1.2     Dec 28, 2019		Bugfixes; more consistent progress indicator; new command line options in demo app
*		1.1.6   Dec  7, 2019		Removed duplicate seed initialization; fixed warnings
*		1.1.5   Jun 16, 2019		In-class initializers; default ctors; naming, shorter code
*		1.1.4   Oct 19, 2016		POISSON_PROGRESS_INDICATOR can be defined outside of the header file, disabled by default
*		1.1.3a  Jun  9, 2016		Update constructor for DefaultPRNG
*		1.1.3   Mar 10, 2016		Header-only library, no global mutable state
*		1.1.2   Apr  9, 2015		Output a text file with XY coordinates
*		1.1.1   May 23, 2014		Initialize PRNG seed, fixed uninitialized fields
*		1.1     May  7, 2014		Support of density maps
*		1.0     May  6, 2014
*/

#pragma once

#include <util_common.h>
#include <glm/glm.hpp>
#include <threadpool/BS_thread_pool.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <random>
#include <vector>

namespace PoissonGenerator {

static const char* Version = "1.6.1 (16/02/2024)";

struct Point {
   Point() = default;
   Point(const float X, const float Y) : x(X), y(Y), m_valid(true) {}
   float x = 0.0f;
   float y = 0.0f;
   bool  m_valid = false;

   [[nodiscard]] constexpr bool isInRectangle() const { return x >= 0 && y >= 0 && x <= 1 && y <= 1; }
   [[nodiscard]] constexpr bool isInCircle() const {
       const float fx = x - 0.5f;
       const float fy = y - 0.5f;
       return (fx * fx + fy * fy) <= 0.25f;
   }

   Point& operator+(const Point& p) { x += p.x; y += p.y; return *this; }
   Point& operator-(const Point& p) { x -= p.x; y -= p.y; return *this; }
};

inline float getDistance(const Point& P1, const Point& P2) {
   return std::sqrt((P1.x - P2.x) * (P1.x - P2.x) + (P1.y - P2.y) * (P1.y - P2.y));
}

namespace detail {

inline bool isInside(const Point& p, const bool isCircle) { return isCircle ? p.isInCircle() : p.isInRectangle(); }

/// Settings shared by the sequential and the tiled generator
struct Params {
    uint32_t  numPoints{};
    bool      isCircle{};
    uint32_t  k{};              // candidates per processed point
    glm::vec2 minDist{};        // x: horizontal, y: vertical (= minDist * aspectRatio)
    bool      isotropic{};
    float     minDist2{};       // squared minDist, isotropic case only
    float     invCellSize{};
    int       gridDim{};
    int       reach{};          // neighbourhood radius in cells that needs to be searched
};

inline std::optional<Params> makeParams(uint32_t numPoints, const bool isCircle, const uint32_t k, float minDist, const float aspectRatio) {
    // if we want to generate a Poisson square shape, multiply the estimate number of points by PI/4 due to reduced shape area
    if (!isCircle) {
        constexpr double Pi_4 = 0.785398163397448309616; // PI/4
        numPoints = static_cast<uint32_t>(Pi_4 * numPoints);
    }

    if (!numPoints || aspectRatio <= 0.f) {
        return std::nullopt;
    }

    if (minDist < 0.f) {
        minDist = std::sqrt(static_cast<float>(numPoints)) / static_cast<float>(numPoints);
    }

    if (minDist <= 0.f) {
        return std::nullopt;
    }

    Params p;
    p.numPoints = numPoints;
    p.isCircle = isCircle;
    p.k = k;
    p.minDist = { minDist, minDist * aspectRatio };
    p.isotropic = p.minDist.x == p.minDist.y;
    p.minDist2 = minDist * minDist;

    // The cell size must be derived from the smaller of the two distances, so that a cell can never hold more than one
    // point (otherwise one gets overwritten and becomes invisible to the neighbourhood check). The search reach must
    // cover the larger distance.
    const float cellSize = std::min(p.minDist.x, p.minDist.y) / std::sqrt(2.f);
    p.invCellSize = 1.f / cellSize;
    p.gridDim = static_cast<int>(std::ceil(1.f / cellSize));
    p.reach = static_cast<int>(std::ceil(std::max(p.minDist.x, p.minDist.y) / cellSize));
    return p;
}

/// uniform floats in [0, 1). The top 24 bits are converted directly instead of using std::uniform_real_distribution:
/// libstdc++'s generate_canonical() may compute a long double log() per call (was ~25% of the runtime), and the
/// result is identical on all standard libraries, so a fixed seed gives the same points everywhere (e.g. Android).
struct Rng {
    explicit Rng(const uint32_t seed) : gen(seed) {}
    float operator()() { return static_cast<float>(gen() >> 8) * 0x1.0p-24f; }
    std::mt19937 gen;
};

inline uint32_t makeSeed(const std::optional<uint32_t>& seed) { return seed ? *seed : std::random_device{}(); }

inline size_t randomIndex(Rng& rng, const size_t size) {
    return std::min(static_cast<size_t>(rng() * static_cast<float>(size)), size - 1);
}

/// O(1) removal of a random element, order doesn't matter
inline Point popRandom(std::vector<Point>& points, Rng& rng) {
    const auto idx = randomIndex(rng, points.size());
    const Point p = points[idx];
    points[idx] = points.back();
    points.pop_back();
    return p;
}

inline Point candidateAround(const Point& p, const Params& par, Rng& rng) {
    const float r = 1.f + rng();
    const float angle = 2.f * static_cast<float>(M_PI) * rng();
    const float s = std::sin(angle);
    const float c = std::cos(angle);
    const float radius = par.isotropic ? par.minDist.x * r : glm::mix(par.minDist.x * r, par.minDist.y * r, std::abs(s));
    return { p.x + radius * c, p.y + radius * s };
}

/// Background grid for the neighbourhood queries. Each cell holds at most one point. Cells store just the position
/// (8 bytes, x < 0 marks an empty cell) to keep the neighbourhood scan cache friendly.
struct Grid {
    explicit Grid(const Params& par) : par(par), cells(static_cast<size_t>(par.gridDim) * par.gridDim, glm::vec2{ -1.f }) {}

    [[nodiscard]] glm::ivec2 cellOf(const Point& p) const {
        return { static_cast<int>(p.x * par.invCellSize), static_cast<int>(p.y * par.invCellSize) };
    }

    [[nodiscard]] bool isInGrid(const glm::ivec2& c) const { return c.x >= 0 && c.y >= 0 && c.x < par.gridDim && c.y < par.gridDim; }

    [[nodiscard]] const glm::vec2& at(const int x, const int y) const { return cells[static_cast<size_t>(y) * par.gridDim + x]; }
    [[nodiscard]] bool isOccupied(const int x, const int y) const { return at(x, y).x >= 0.f; }

    void insert(const Point& p) {
        if (const auto c = cellOf(p); isInGrid(c)) {
            cells[static_cast<size_t>(c.y) * par.gridDim + c.x] = { p.x, p.y };
        }
    }

    /// true if there is a point closer than minDist to p
    [[nodiscard]] bool hasConflict(const Point& p) const {
        if (par.isotropic) {
            return anyNeighbour(p, [&](const glm::vec2& q) {
                const float dx = q.x - p.x;
                const float dy = q.y - p.y;
                return dx * dx + dy * dy < par.minDist2;
            });
        }
        return anyNeighbour(p, [&](const glm::vec2& q) {
            return std::abs(q.x - p.x) < par.minDist.x && std::abs(q.y - p.y) < par.minDist.y;
        });
    }

    template <typename Pred>
    [[nodiscard]] bool anyNeighbour(const Point& p, Pred&& pred) const {
        const auto c = cellOf(p);
        const int x0 = std::max(c.x - par.reach, 0);
        const int x1 = std::min(c.x + par.reach, par.gridDim - 1);
        const int y0 = std::max(c.y - par.reach, 0);
        const int y1 = std::min(c.y + par.reach, par.gridDim - 1);

        for (int y = y0; y <= y1; ++y) {
            const glm::vec2* row = &cells[static_cast<size_t>(y) * par.gridDim];
            for (int x = x0; x <= x1; ++x) {
                if (row[x].x >= 0.f && pred(row[x])) {
                    return true;
                }
            }
        }
        return false;
    }

    const Params           par; // copy, so the hot loops don't go through a reference
    std::vector<glm::vec2> cells;
};

/// thread pool used by generatePoissonPoints() when no pool is passed in. Created on first use.
inline BS::thread_pool<>& sharedPool() {
    static BS::thread_pool<> pool;
    return pool;
}

} // namespace detail

static Point generateRandomPointAround(const Point& p, float minDist) {
    const float R1 = ara::getRandF(0.f, 1.f);
    const float R2 = ara::getRandF(0.f, 1.f);

    const float radius = minDist * (R1 + 1.0f);
    const float angle = 2.f * static_cast<float>(M_PI) * R2;

    return {p.x + radius * std::cos(angle), p.y + radius * std::sin(angle)};
}

static Point generateRandomPointAround(const Point& p, const glm::vec2& minDist) {
   if (minDist.x == minDist.y) {
        return generateRandomPointAround(p, minDist.x);
   } else {
       const float R1 = ara::getRandF(0.f, 1.f);
       const float R2 = ara::getRandF(0.f, 1.f);

       const glm::vec2 radius = minDist * (R1 + 1.f);
       const float angle = 2.f * static_cast<float>(M_PI) * R2;

       const float y = std::sin(angle);
       float ellipticRadius = glm::mix(radius.x, radius.y, std::abs(y));
       return {p.x + ellipticRadius * std::cos(angle),
               p.y + ellipticRadius * y};
   }
}


/**
  Single threaded Poisson disk sampling (Bridson).

  numPoints      - maximum number of points (in the rectangle case scaled by PI/4, see below)
  isCircle       - 'true' to fill a circle, 'false' to fill a rectangle
  newPointsCount - refer to bridson-siggraph07-poissondisk.pdf for details (the value 'k')
  minDist        - minimal distance between points, use a negative value for an estimate based on numPoints
  aspectRatio    - the vertical minimal distance is minDist * aspectRatio
  seed           - fixed seed for reproducible results, random if not set

  If numPoints is reached before the area is filled, generation stops and the points only cover the region grown
  around the first point.
**/
inline std::vector<Point> generatePoissonPointsSequential(const uint32_t numPoints,
                                                          const bool isCircle = true,
                                                          const uint32_t newPointsCount = 30,
                                                          const float minDist = -1.0f,
                                                          const float aspectRatio = 1.f,
                                                          const std::optional<uint32_t> seed = std::nullopt) {
    const auto par = detail::makeParams(numPoints, isCircle, newPointsCount, minDist, aspectRatio);
    if (!par) {
        return {};
    }

    detail::Rng        rng(detail::makeSeed(seed));
    detail::Grid       grid(*par);
    std::vector<Point> samplePoints;
    std::vector<Point> processList;
    samplePoints.reserve(par->numPoints);

    Point firstPoint;
    do {
        firstPoint = Point(rng(), rng());
    } while (!detail::isInside(firstPoint, isCircle));

    processList.emplace_back(firstPoint);
    samplePoints.emplace_back(firstPoint);
    grid.insert(firstPoint);

    // generate new points for each point in the queue
    while (!processList.empty() && samplePoints.size() < par->numPoints) {
        const Point point = detail::popRandom(processList, rng);
        for (uint32_t i = 0; i < par->k && samplePoints.size() < par->numPoints; ++i) {
            const Point newPoint = detail::candidateAround(point, *par, rng);
            if (detail::isInside(newPoint, isCircle) && !grid.hasConflict(newPoint)) {
                processList.emplace_back(newPoint);
                samplePoints.emplace_back(newPoint);
                grid.insert(newPoint);
            }
        }
    }

    return samplePoints;
}

/**
  Multithreaded Poisson disk sampling. Same parameters and distance guarantees as generatePoissonPointsSequential().

  The unit square is divided into tiles at least one interaction radius wide. The tiles are processed in 4 phases
  (2x2 checkerboard), tiles of the same phase are separated by a whole tile, so they can't interfere and run in parallel
  without any locking. Each tile runs Bridson's algorithm seeded with the points of the already processed neighbour
  tiles, so there are no seams. Each tile has its own deterministic RNG, so a fixed seed gives identical results
  independent of the thread scheduling.

  If more than numPoints points fit, the whole area is filled and then randomly thinned to numPoints, so the result
  still covers the whole area (unlike the sequential version).

  Must not be called from a task running on the same pool (the pool waits for the tiles).
**/
inline std::vector<Point> generatePoissonPoints(BS::thread_pool<>& pool,
                                                const uint32_t numPoints,
                                                const bool isCircle = true,
                                                const uint32_t newPointsCount = 30,
                                                const float minDist = -1.0f,
                                                const float aspectRatio = 1.f,
                                                const std::optional<uint32_t> seed = std::nullopt) {
    const auto par = detail::makeParams(numPoints, isCircle, newPointsCount, minDist, aspectRatio);
    if (!par) {
        return {};
    }

    const uint32_t baseSeed = detail::makeSeed(seed);
    detail::Grid   grid(*par);

    // Same colour tiles are one tile apart, so a tile must be at least 'reach' cells wide. Larger tiles for big grids
    // to keep the per-tile overhead low.
    const int tileCells = std::max(par->reach, par->gridDim / 64);
    const int numTiles = (par->gridDim + tileCells - 1) / tileCells;
    std::vector<std::vector<Point>> tilePoints(static_cast<size_t>(numTiles) * numTiles);

    auto runTile = [&](const int tx, const int ty) {
        detail::Rng rng(baseSeed ^ static_cast<uint32_t>(ty * numTiles + tx) * 2654435761u);

        // tile bounds in cells
        const int cx0 = tx * tileCells;
        const int cy0 = ty * tileCells;
        const int cx1 = std::min(cx0 + tileCells, par->gridDim);
        const int cy1 = std::min(cy0 + tileCells, par->gridDim);
        auto inTile = [&](const Point& p) {
            const auto c = grid.cellOf(p);
            return p.x >= 0.f && p.y >= 0.f && c.x >= cx0 && c.x < cx1 && c.y >= cy0 && c.y < cy1;
        };
        auto accept = [&](const Point& p) { return inTile(p) && detail::isInside(p, isCircle) && !grid.hasConflict(p); };

        auto& out = tilePoints[static_cast<size_t>(ty) * numTiles + tx];
        std::vector<Point> processList;

        // Seed with the points of the neighbour tiles near the border, so this tile seamlessly continues them.
        // Candidates around them are only accepted inside this tile.
        for (int y = std::max(cy0 - par->reach, 0); y < std::min(cy1 + par->reach, par->gridDim); ++y) {
            for (int x = std::max(cx0 - par->reach, 0); x < std::min(cx1 + par->reach, par->gridDim); ++x) {
                const bool isOwnCell = x >= cx0 && x < cx1 && y >= cy0 && y < cy1;
                if (!isOwnCell && grid.isOccupied(x, y)) {
                    processList.emplace_back(grid.at(x, y).x, grid.at(x, y).y);
                }
            }
        }

        // a few random darts in case there are no neighbours yet
        const float lx = static_cast<float>(cx0) / par->invCellSize;
        const float ly = static_cast<float>(cy0) / par->invCellSize;
        const float hx = std::min(static_cast<float>(cx1) / par->invCellSize, 1.f);
        const float hy = std::min(static_cast<float>(cy1) / par->invCellSize, 1.f);
        for (int i = 0; i < 8 && processList.size() < 2; ++i) {
            if (const Point p(lx + rng() * (hx - lx), ly + rng() * (hy - ly)); accept(p)) {
                grid.insert(p);
                out.emplace_back(p);
                processList.emplace_back(p);
            }
        }

        while (!processList.empty()) {
            const Point point = detail::popRandom(processList, rng);
            for (uint32_t i = 0; i < par->k; ++i) {
                if (const Point newPoint = detail::candidateAround(point, *par, rng); accept(newPoint)) {
                    grid.insert(newPoint);
                    out.emplace_back(newPoint);
                    processList.emplace_back(newPoint);
                }
            }
        }
    };

    std::vector<glm::ivec2> phaseTiles;
    for (int phase = 0; phase < 4; ++phase) {
        phaseTiles.clear();
        for (int ty = phase >> 1; ty < numTiles; ty += 2) {
            for (int tx = phase & 1; tx < numTiles; tx += 2) {
                phaseTiles.emplace_back(tx, ty);
            }
        }
        pool.submit_loop(size_t{0}, phaseTiles.size(), [&](const size_t i) { runTile(phaseTiles[i].x, phaseTiles[i].y); }).wait();
    }

    size_t total = 0;
    for (const auto& t : tilePoints) {
        total += t.size();
    }

    std::vector<Point> samplePoints;
    samplePoints.reserve(total);
    for (const auto& t : tilePoints) {
        samplePoints.insert(samplePoints.end(), t.begin(), t.end());
    }

    // too many points: random thinning (partial Fisher-Yates), keeps the coverage uniform. Removing points can't
    // violate the minimum distance.
    if (samplePoints.size() > par->numPoints) {
        detail::Rng rng(baseSeed ^ 0x9e3779b9u);
        for (size_t i = 0; i < par->numPoints; ++i) {
            std::swap(samplePoints[i], samplePoints[i + detail::randomIndex(rng, samplePoints.size() - i)]);
        }
        samplePoints.resize(par->numPoints);
    }

    return samplePoints;
}

/// Multithreaded Poisson disk sampling on a shared internal thread pool, see the overload above.
inline std::vector<Point> generatePoissonPoints(const uint32_t numPoints,
                                                const bool isCircle = true,
                                                const uint32_t newPointsCount = 30,
                                                const float minDist = -1.0f,
                                                const float aspectRatio = 1.f,
                                                const std::optional<uint32_t> seed = std::nullopt) {
    return generatePoissonPoints(detail::sharedPool(), numPoints, isCircle, newPointsCount, minDist, aspectRatio, seed);
}

static Point sampleVogelDisk(uint32_t idx, uint32_t numPoints, float phi) {
   constexpr float kGoldenAngle = 2.4f;

   const float r = sqrtf(float(idx) + 0.5f) / sqrtf(float(numPoints));
   const float theta = static_cast<float>(idx) * kGoldenAngle + phi;

   return {r * cosf(theta), r * sinf(theta)};
}

/**
  Return a vector of generated points
**/
static std::vector<Point> generateVogelPoints(const uint32_t numPoints, const bool isCircle = true, const float phi = 0.0f, const Point center = Point(0.5f, 0.5f)) {
   std::vector<Point> samplePoints;
   samplePoints.reserve(numPoints);

   const uint32_t numSamples = isCircle ? 4 * numPoints : numPoints;

   for (uint32_t i = 0; i != numPoints; i++) {
       const Point p = sampleVogelDisk(i, numSamples, phi * 3.141592653f / 180.0f) + center;
       samplePoints.push_back(p);
   }

   return samplePoints;
}

/**
  Return a vector of generated points
**/
static std::vector<Point> generateJitteredGridPoints(const uint32_t numPoints,
                                             const bool isCircle = false,
                                             const float jitterRadius = 0.004f,
                                             const Point center = Point(0.5f, 0.5f)) {
   std::vector<Point> samplePoints;
   samplePoints.reserve(numPoints);

   const auto gridSize = static_cast<uint32_t>(sqrt(numPoints));

   for (uint32_t x = 0; x != gridSize; x++) {
       for (uint32_t y = 0; y != gridSize; y++) {
           Point p;
           do {
               const Point offs = generateRandomPointAround(Point(0, 0), jitterRadius) - center + Point(0.5f, 0.5f);
               p = Point(static_cast<float>(x) / static_cast<float>(gridSize), static_cast<float>(y) / static_cast<float>(gridSize)) + offs;
               // generate a new point until it is within the boundaries
           } while (!p.isInRectangle());

           if (isCircle && !p.isInCircle()){
               continue;
           }

           samplePoints.push_back(p);
       }
   }

   return samplePoints;
}

// http://holger.dammertz.org/stuff/notes_HammersleyOnHemisphere.html
static float radicalInverse_VdC(uint32_t bits) {
   bits = (bits << 16u) | (bits >> 16u);
   bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
   bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
   bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
   bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
   return float(float(bits) * 2.3283064365386963e-10); // / 0x100000000
}

static Point hammersley2d(uint32_t i, uint32_t N) {
   return {float(i) / float(N), radicalInverse_VdC(i)};
}

/**
  Return a vector of generated points
**/
static std::vector<Point> generateHammersleyPoints(const uint32_t numPoints) {
   std::vector<Point> samplePoints;
   samplePoints.reserve(numPoints);

   for (uint32_t i = 0; i != numPoints; i++) {
       Point p = hammersley2d(i, numPoints);
       samplePoints.push_back(p);
   }
   return samplePoints;
}

static std::vector<uint8_t> generateBitmap(const int width, const int height, std::vector<Point>& points) {
    // prepare BGR image
    std::vector<uint8_t> Img;
    Img.resize(3 * width * height);

    for (auto i = points.begin(); i != points.end(); i++) {
        const auto x = static_cast<int>(i->x * width);
        const auto y = static_cast<int>(i->y * height);
        if (x < 0 || y < 0 || x >= width || y >= height) {
            continue;
        }
        const int Base = 3 * (x + y * width);
        Img[Base + 0] = Img[Base + 1] = Img[Base + 2] = 255;
    }
    return Img;
}

} // namespace PoissonGenerator
