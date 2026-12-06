#pragma once

#include "GLBaseUnitTestCommon.h"
#include <GeoPrimitives/Polygon.h>

namespace ara::GLBaseUnitTest {

/// a textured rectangle covering -0.9|0.9 with all points flagged as texture base points
inline std::unique_ptr<Polygon> makeTexturedRect(ShaderCollector& shCol) {
    struct Pt { glm::vec2 pos, tex; };
    constexpr std::array<Pt, 4> pts{{
        {{-0.9f, 0.9f}, {0.f, 1.f}},
        {{-0.9f, -0.9f}, {0.f, 0.f}},
        {{0.9f, -0.9f}, {1.f, 0.f}},
        {{0.9f, 0.9f}, {1.f, 1.f}},
    }};

    auto poly = std::make_unique<Polygon>(&shCol);
    for (const auto& [pos, tex] : pts) {
        poly->addPoint(0, pos.x, pos.y, tex.x, tex.y)->texBasePoint = true;
    }
    return poly;
}

}
