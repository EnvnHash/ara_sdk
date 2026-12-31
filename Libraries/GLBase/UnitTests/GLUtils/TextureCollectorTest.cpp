#include "GLBaseUnitTestCommon.h"
#include <AssetLoader.h>
#include <Utils/TextureCollector.h>

#include <fstream>

namespace ara::GLBaseUnitTest::TextureCollectorTest {

using TextureCollectorTest = GLBaseTest;

std::vector<uint8_t> readFile(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

TEST_F(TextureCollectorTest, AddCachesByFileName) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase           glbase;
    TextureCollector tc;
    tc.init(&glbase);

    EXPECT_EQ(tc.add(std::filesystem::path{}), nullptr);

    const auto path = testData("loadTexTest.png");
    auto       tex  = tc.add(path);
    ASSERT_NE(tex, nullptr);
    EXPECT_NE(tex->getId(), 0u);
    EXPECT_EQ(tex->getWidth(), 64u);
    EXPECT_GT(tex->getMipMapLevels(), 1u);

    const auto id = tex->getId();
    EXPECT_EQ(tc.add(path), tex);
    EXPECT_EQ(tex->getId(), id);

    auto other = tc.add(testData("freeimage_test_img.png"));
    ASSERT_NE(other, nullptr);
    EXPECT_NE(other, tex);
    EXPECT_EQ(other->getWidth(), 32u);
}

TEST_F(TextureCollectorTest, ReloadsChangedFile) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase           glbase;
    TextureCollector tc;
    tc.init(&glbase);

    const auto path = std::filesystem::absolute("TextureCollectorReload.png");
    std::filesystem::copy_file(testData("loadTexTest.png"), path, std::filesystem::copy_options::overwrite_existing);
    auto tex = tc.add(path);
    ASSERT_NE(tex, nullptr);
    EXPECT_EQ(tex->getWidth(), 64u);

    // replace the file by a different image with a newer modification time
    std::filesystem::copy_file(testData("freeimage_test_img.png"), path, std::filesystem::copy_options::overwrite_existing);
    std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + std::chrono::seconds(10));
    tex = tc.add(path);
    ASSERT_NE(tex, nullptr);
    EXPECT_EQ(tex->getWidth(), 32u);
    EXPECT_EQ(tc.add(path), tex);
}

TEST_F(TextureCollectorTest, AddFromMemory) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase           glbase;
    TextureCollector tc;
    const auto       dataPath = testData("");

    EXPECT_EQ(tc.addFromMem("loadTexTest.png", dataPath, 1), nullptr);  // no GLBase set
    tc.init(&glbase);

    auto tex = tc.addFromMem("loadTexTest.png", dataPath, 1);
    ASSERT_NE(tex, nullptr);
    EXPECT_EQ(tex->getWidth(), 64u);
    EXPECT_EQ(tex->getMipMapLevels(), 1u);

    auto vp     = readFile(testData("freeimage_test_img.png"));
    auto fromVp = tc.add(vp, "fromVector", nullptr, 1);
    ASSERT_NE(fromVp, nullptr);
    EXPECT_EQ(fromVp->getWidth(), 32u);
    // added textures get clamped borders and linear filtering
    GLint wrap = 0;
    glBindTexture(GL_TEXTURE_2D, fromVp->getId());
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, &wrap);
    EXPECT_EQ(wrap, GL_CLAMP_TO_BORDER);

    std::vector<uint8_t> empty;
    EXPECT_EQ(tc.add(empty, "empty", nullptr, 1), nullptr);
}

TEST_F(TextureCollectorTest, ClearDeletesTexturesAndCallsRemoveCallbacks) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase           glbase;
    TextureCollector tc;
    tc.init(&glbase);

    const auto pathA = testData("loadTexTest.png"), pathB = testData("freeimage_test_img.png");
    const auto idA = tc.add(pathA)->getId(), idB = tc.add(pathB)->getId();

    int cbA = 0, cbB = 0;
    tc.addRemoveCb(pathA.string(), [&] { ++cbA; });
    tc.addRemoveCb(pathB.string(), [&] { ++cbB; });
    tc.removeRemoveCb(pathB.string());
    tc.addRemoveCb("notInCollector", [] { FAIL(); });

    tc.clear();
    EXPECT_EQ(cbA, 1);
    EXPECT_EQ(cbB, 0);
    EXPECT_FALSE(glIsTexture(idA));
    EXPECT_FALSE(glIsTexture(idB));

    // can be used again after clearing
    EXPECT_NE(tc.add(pathA), nullptr);
}

TEST_F(TextureCollectorTest, RemoveCallbackPerOwner) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase           glbase;
    TextureCollector tc;
    tc.init(&glbase);
    const auto pathA = testData("loadTexTest.png"), pathB = testData("freeimage_test_img.png");
    tc.add(pathA);
    tc.add(pathB);

    int first = 0, second = 0, destroyed = 0, moved = 0;
    TextureRemoveCb cbFirst, cbSecond, cbMoved;
    cbFirst.set(tc, pathA.string(), [&] { ++first; });
    cbSecond.set(tc, pathA.string(), [&] { ++second; });
    {
        TextureRemoveCb cb;
        cb.set(tc, pathA.string(), [&] { ++destroyed; });
    }
    cbMoved.set(tc, pathA.string(), [&] { moved += 10; });
    cbMoved.set(tc, pathB.string(), [&] { ++moved; });

    tc.clear();
    EXPECT_EQ(first, 1);
    EXPECT_EQ(second, 1);
    EXPECT_EQ(destroyed, 0);
    EXPECT_EQ(moved, 1);
}

TEST_F(TextureCollectorTest, RemoveCallbackOutlivesCollector) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase          glbase;
    int             called = 0;
    TextureRemoveCb cb;
    {
        TextureCollector tc;
        tc.init(&glbase);
        const auto path = testData("loadTexTest.png");
        tc.add(path);
        cb.set(tc, path.string(), [&] { ++called; });
    }
    EXPECT_EQ(called, 1);
}

// BUG: checkForExistence() ignores its dataPath argument and checks the modification time of the bare file name
// (relative to the asset path), so a second addFromMem() with a relative file name throws or reloads
TEST_F(TextureCollectorTest, DISABLED_AddFromMemCachesRelativeName) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLBase           glbase;
    TextureCollector tc;
    tc.init(&glbase);
    const auto oldAssetPath = AssetLoader::getAssetPath();
    AssetLoader::setAssetPath(std::filesystem::temp_directory_path());

    auto tex = tc.addFromMem("loadTexTest.png", testData(""), 1);
    ASSERT_NE(tex, nullptr);
    const auto id = tex->getId();
    EXPECT_NO_THROW(EXPECT_EQ(tc.addFromMem("loadTexTest.png", testData(""), 1), tex));
    EXPECT_EQ(tex->getId(), id);
    AssetLoader::setAssetPath(oldAssetPath);
}

}  // namespace ara::GLBaseUnitTest::TextureCollectorTest
