#pragma once

#include "GLBaseUnitTestCommon.h"

#include <Asset/AssetColor.h>
#include <Asset/AssetFont.h>
#include <Asset/AssetImageSection.h>
#include <Asset/AssetImageSource.h>
#include <Asset/AssetManager.h>
#include <Asset/ResSrcFile.h>

#include <fstream>

namespace ara::GLBaseUnitTest::AssetTest {

inline void writeTextFile(const std::filesystem::path& p, const std::string& content) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary);
    ASSERT_TRUE(out.is_open() && (out << content)) << "failed to write " << p.string();
}

/// parses res file content into a fresh tree without any GL dependency (no preprocessing)
inline std::unique_ptr<ResNode> parseRes(const std::string& content, bool* ok = nullptr) {
    auto                 root = std::make_unique<ResNode>("root", nullptr);
    SrcFile              src(nullptr);
    std::vector<uint8_t> vp(content.begin(), content.end());
    const bool           res = src.process(root.get(), vp);
    if (ok) {
        *ok = res;
    } else {
        EXPECT_TRUE(res);
    }
    return root;
}

/// parse + preprocess (typed asset nodes) + process + load, the same steps as AssetManager::load.
/// must not contain image nodes (their Texture needs a GL context)
inline std::unique_ptr<ResNode> buildRes(const std::string& content) {
    auto root = parseRes(content);
    root->preprocess();
    root->process();
    EXPECT_TRUE(root->load());
    return root;
}

/// fixture that writes a res file (plus optional files from UnitTests/data) into its own res root folder
/// and initializes a GLBase with it. Each test file must use a distinct folder name.
class AssetResTest : public ::testing::Test {
protected:
    void TearDown() override {
        if (glBase) {
            glBase->destroy(true);
            glBase.reset();
        }
    }

    static std::filesystem::path resRoot(const std::string& dir) { return std::filesystem::current_path() / dir; }

    /// call through ASSERT_NO_FATAL_FAILURE(). The GL context is left current.
    void initGLBase(const std::string& dir, const std::string& content, const std::vector<std::string>& dataFiles = {}) {
        const auto root = resRoot(dir);
        std::filesystem::remove_all(root);
        ASSERT_NO_FATAL_FAILURE(writeTextFile(root / kResFile, content));
        for (const auto& f : dataFiles) {
            std::filesystem::copy_file(testData(f), root / f, std::filesystem::copy_options::overwrite_existing);
        }

        glBase = std::make_unique<GLBase>();
        glBase->setResFile(kResFile);
        glBase->setResRootPath(dir);
        glBase->setLoadMouseCursorIcons(false);
        glBase->setContinousChangeCheck(false);
        ASSERT_TRUE(glBase->init());
        am = glBase->getAssetManager();
        ASSERT_NE(am, nullptr);
        glBase->makeCurrent();
    }

    static inline const std::string kResFile = "res.txt";
    std::unique_ptr<GLBase>         glBase;
    AssetManager*                   am = nullptr;
};

}  // namespace ara::GLBaseUnitTest::AssetTest
