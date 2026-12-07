//
// Created by hahne on 22.04.2025.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//

#pragma once

#include <gtest/gtest.h>

#ifdef _WIN32
#include <crtdbg.h>
#endif

#include <GLBase.h>
#include <GeoPrimitives/Quad.h>
#include <Utils/Texture.h>
#include "threadpool/BS_thread_pool.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <set>
#include <sstream>
#include <thread>
#include <unordered_map>
#include <vector>

namespace ara::GLBaseUnitTest {

inline BS::thread_pool g_thread_pool;

// ------------------------------------------------------------------------------------------------
// Colors
// ------------------------------------------------------------------------------------------------

/// 8 bit RGBA pixel. std::array is used so that gtest prints readable values on failure.
using Rgba = std::array<int, 4>;

inline constexpr glm::vec4 kRed{1.f, 0.f, 0.f, 1.f};

inline constexpr Rgba kRedPx{255, 0, 0, 255};
inline constexpr Rgba kGreenPx{0, 255, 0, 255};
inline constexpr Rgba kBluePx{0, 0, 255, 255};
inline constexpr Rgba kCyanPx{0, 255, 255, 255};
inline constexpr Rgba kMagentaPx{255, 0, 255, 255};
inline constexpr Rgba kYellowPx{255, 255, 0, 255};
inline constexpr Rgba kBlackPx{0, 0, 0, 255};

// ------------------------------------------------------------------------------------------------
// Files
// ------------------------------------------------------------------------------------------------

/// absolute path to a file inside the UnitTests/data folder
inline std::filesystem::path testData(const std::string& name) {
    return std::filesystem::path(__FILE__).parent_path() / "data" / name;
}

struct BitmapDeleter {
    void operator()(FIBITMAP* b) const { if (b) FreeImage::Unload(b); }
};
using BitmapPtr = std::unique_ptr<FIBITMAP, BitmapDeleter>;

inline BitmapPtr loadBitmap(const std::filesystem::path& p) {
    return BitmapPtr(FreeImage::Load(p.string(), nullptr));
}

// ------------------------------------------------------------------------------------------------
// Bitmap comparison
// ------------------------------------------------------------------------------------------------

struct CompareOpts {
    uint8_t eps        = 0;
    bool    swapRB     = false;  ///< reference is BGRA (FreeImage), actual is RGBA (OpenGL)
    bool    checkAlpha = true;
};

/// compares two tightly packed 4 channel bitmaps, rows are distributed over the thread pool
inline void compareBitmaps(const GLubyte* actual, const GLubyte* ref, uint32_t width, uint32_t height,
                           const CompareOpts& opt = {}) {
    struct Result {
        size_t     mismatches = 0;
        glm::uvec2 firstPos{};
        Rgba       firstActual{}, firstRef{};
    };

    const auto     nrThreads = std::max<uint32_t>(1, std::min<uint32_t>(g_thread_pool.get_thread_count(), height));
    const uint32_t rowsPerThread = (height + nrThreads - 1) / nrThreads;
    std::vector<Result> results(nrThreads);
    std::vector<std::future<void>> futures;

    for (uint32_t t = 0; t < nrThreads; ++t) {
        futures.emplace_back(g_thread_pool.submit_task([&, t] {
            auto& res = results[t];
            const uint32_t yEnd = std::min(height, (t + 1) * rowsPerThread);
            for (uint32_t y = t * rowsPerThread; y < yEnd; ++y) {
                for (uint32_t x = 0; x < width; ++x) {
                    const size_t offs = (static_cast<size_t>(y) * width + x) * 4;
                    const GLubyte* a = actual + offs;
                    const GLubyte* r = ref + offs;
                    const Rgba pa{a[0], a[1], a[2], a[3]};
                    const Rgba pr = opt.swapRB ? Rgba{r[2], r[1], r[0], r[3]} : Rgba{r[0], r[1], r[2], r[3]};
                    const int nrChan = opt.checkAlpha ? 4 : 3;
                    for (int c = 0; c < nrChan; ++c) {
                        if (std::abs(pa[c] - pr[c]) > opt.eps) {
                            if (!res.mismatches++) {
                                res.firstPos = {x, y};
                                res.firstActual = pa;
                                res.firstRef = pr;
                            }
                            break;
                        }
                    }
                }
            }
        }));
    }

    for (auto& f : futures) {
        f.wait();
    }

    size_t total = 0;
    for (const auto& r : results) {
        if (r.mismatches && !total) {
            ADD_FAILURE() << "first mismatching pixel at (" << r.firstPos.x << ", " << r.firstPos.y << "): actual "
                          << ::testing::PrintToString(r.firstActual) << " reference "
                          << ::testing::PrintToString(r.firstRef);
        }
        total += r.mismatches;
    }
    EXPECT_EQ(total, 0u) << "pixels differing by more than " << static_cast<int>(opt.eps);
}

/// compares an RGBA framebuffer download to an image file (FreeImage loads BGRA)
inline void compareBitmapToFile(const std::vector<GLubyte>& data, const std::filesystem::path& p, uint32_t width,
                                uint32_t height, uint8_t eps) {
    const auto bitmap = loadBitmap(p);
    ASSERT_TRUE(bitmap) << "couldn't load " << p.string();
    const auto size = FreeImage::GetSizeFromBitmap(bitmap.get());
    ASSERT_EQ(size[0], width);
    ASSERT_EQ(size[1], height);
    ASSERT_GE(data.size(), static_cast<size_t>(width) * height * 4);
    compareBitmaps(data.data(), FreeImage::GetBits(bitmap.get()), width, height, {.eps = eps, .swapRB = true});
}

inline void compareTwoFiles(const std::filesystem::path& path1, const std::filesystem::path& path2, uint8_t eps = 0) {
    const auto b1 = loadBitmap(path1);
    const auto b2 = loadBitmap(path2);
    ASSERT_TRUE(b1) << "couldn't load " << path1.string();
    ASSERT_TRUE(b2) << "couldn't load " << path2.string();

    const auto size = FreeImage::GetSizeFromBitmap(b1.get());
    ASSERT_EQ(size, FreeImage::GetSizeFromBitmap(b2.get()));
    compareBitmaps(FreeImage::GetBits(b1.get()), FreeImage::GetBits(b2.get()), size[0], size[1], {.eps = eps});
}

// ------------------------------------------------------------------------------------------------
// Rendering
// ------------------------------------------------------------------------------------------------

inline void beginFrame(const glm::ivec2& size) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glViewport(0, 0, size.x, size.y);
}

/// full viewport quad (normalized -1|1)
inline std::unique_ptr<Quad> makeQuad(const glm::vec4& color = kRed) {
    return std::make_unique<Quad>(QuadInitParams{.color = color});
}

/// draws the quad with an identity model-view-projection matrix
inline void drawQuad(Quad& quad, Shaders* shader) {
    shader->begin();
    shader->setIdentMatrix4fv("m_pvm");
    quad.draw();
}

/// draws the quad with the standard texture shader, the texture bound to unit 0
inline void drawTexQuad(Quad& quad, Shaders* texShader, GLuint texId) {
    texShader->begin();
    texShader->setIdentMatrix4fv("m_pvm");
    texShader->setUniform1i("tex", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texId);
    quad.draw();
}

/// draws a red quad into a viewport of the given size using the collector's standard color shader
inline void drawRedQuad(ShaderCollector& shCol, const glm::ivec2& viewport) {
    const auto quad = makeQuad();
    beginFrame(viewport);
    drawQuad(*quad, shCol.getStdCol());
}

// ------------------------------------------------------------------------------------------------
// Read back
// ------------------------------------------------------------------------------------------------

/// synchronous download of an RGBA region of the given buffer
inline std::vector<GLubyte> readPixels(const glm::ivec2& size, const glm::ivec2& pos = {}, GLenum buffer = GL_BACK) {
    std::vector<GLubyte> data(static_cast<size_t>(size.x) * size.y * 4);
    glReadBuffer(buffer);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(pos.x, pos.y, size.x, size.y, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
    return data;
}

inline Rgba pixelAt(const std::vector<GLubyte>& data, int width, const glm::ivec2& pos) {
    const auto p = &data[(static_cast<size_t>(pos.y) * width + pos.x) * 4];
    return {p[0], p[1], p[2], p[3]};
}

inline Rgba readPixel(const glm::ivec2& pos, GLenum buffer = GL_BACK) {
    return pixelAt(readPixels({1, 1}, pos, buffer), 1, {0, 0});
}

// ------------------------------------------------------------------------------------------------
// Math
// ------------------------------------------------------------------------------------------------

template <glm::length_t L>
void expectVecNear(const glm::vec<L, float>& a, const glm::vec<L, float>& b, float eps = 1e-5f) {
    for (glm::length_t i = 0; i < L; i++) {
        EXPECT_NEAR(a[i], b[i], eps) << glm::to_string(a) << " vs " << glm::to_string(b);
    }
}

// ------------------------------------------------------------------------------------------------
// Windows and threads
// ------------------------------------------------------------------------------------------------

/// sleeps until pred() is true or the timeout elapsed. If pollEvents is set, glfw events are processed between the
/// checks (e.g. X11 window changes are asynchronous). Returns false on timeout
template <typename P>
bool waitFor(P pred, bool pollEvents = true, std::chrono::milliseconds interval = std::chrono::milliseconds(5),
             std::chrono::milliseconds timeout = std::chrono::milliseconds(3000)) {
    const auto end = std::chrono::steady_clock::now() + timeout;
    while (!pred()) {
        if (std::chrono::steady_clock::now() > end) {
            return false;
        }
        if (pollEvents) {
            glfwPollEvents();
        }
        std::this_thread::sleep_for(interval);
    }
    return true;
}

/// creates count windows side by side. if glBase is set, the windows share its context
inline void createWindows(std::vector<GLFWWindow>& windows, GLBase* glBase = nullptr) {
    for (int i = 0; i < static_cast<int>(windows.size()); i++) {
        ASSERT_TRUE(windows[i].init(glWinPar{
            .doInit    = false,  // glfw must be initialized once on the main thread
            .shift     = {300 * i, 100},
            .size      = {200, 200},
            .shareCont = glBase ? static_cast<void*>(glBase->getGlfwHnd()) : nullptr,
        }));
        if (!glBase) {
            ASSERT_TRUE(initGLEW());
        }
    }
}

/// runs f(i) for each window on a separate thread, with the window's context current
inline void runPerWindowThread(std::vector<GLFWWindow>& windows, const std::function<void(int)>& f) {
    glfwMakeContextCurrent(nullptr);
    std::vector<std::thread> threads;
    threads.reserve(windows.size());
    for (int i = 0; i < static_cast<int>(windows.size()); i++) {
        threads.emplace_back([&windows, &f, i] {
            windows[i].makeCurrent();
            f(i);
            glfwMakeContextCurrent(nullptr);
        });
    }
    for (auto& t : threads) {
        t.join();
    }
}

inline void destroyWindows(std::vector<GLFWWindow>& windows) {
    for (auto& w : windows) {
        w.destroy(false);
    }
    glfwTerminate();
}

// ------------------------------------------------------------------------------------------------
// Fixture
// ------------------------------------------------------------------------------------------------

/// common fixture for all GLBaseTest tests. Owns an optional test window that is destroyed on TearDown.
/// GL resources must be released before TearDown, so keep them local to the test body.
class GLBaseTest : public ::testing::Test {
protected:
    void TearDown() override {
        if (m_winCreated) {
            m_win.destroy();
            m_winCreated = false;
        }
    }

    /// creates the window, makes its context current and initializes GLEW.
    /// call through ASSERT_NO_FATAL_FAILURE()
    void createWindow(const glWinPar& gp) {
        ASSERT_TRUE(m_win.create(gp));
        m_winCreated = true;
        ASSERT_TRUE(initGLEW());
    }

    void createWindow(const glm::ivec2& size) { createWindow(glWinPar{.shift = {100, 100}, .size = size}); }

    [[nodiscard]] glm::ivec2 winSize() { return m_win.getSize(); }

    /// downloads the whole window
    [[nodiscard]] std::vector<GLubyte> readWindow(GLenum buffer = GL_BACK) {
        return readPixels(winSize(), {}, buffer);
    }

    GLFWWindow m_win;
    bool       m_winCreated = false;
};

#ifdef _WIN32
static bool checkMemLeak(_CrtMemState& sNew, _CrtMemState& sOld, _CrtMemState& sDiff) {
    _CrtMemCheckpoint(&sNew);  // take a snapshot
    if (!_CrtMemDifference(&sDiff, &sOld, &sNew)) {
        return false;
    }
    LOG << "-----------_CrtMemDumpStatistics ---------";
    _CrtMemDumpStatistics(&sDiff);
    OutputDebugStringA("-----------_CrtMemDumpAllObjectsSince ---------");
    _CrtMemDumpAllObjectsSince(&sOld);
    OutputDebugStringA("-----------_CrtDumpMemoryLeaks ---------");
    _CrtDumpMemoryLeaks();
    return true;
}
#endif

}  // namespace ara::GLBaseUnitTest
