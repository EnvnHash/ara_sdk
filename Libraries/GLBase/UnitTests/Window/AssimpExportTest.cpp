#include "GLBaseUnitTestCommon.h"

#ifdef ARA_USE_ASSIMP

#include <Assimp/AssimpExport.h>
#include <Shaders/ShaderUtils/ShaderBuffer.h>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

namespace ara::GLBaseUnitTest::AssimpExportTest {

class AssimpExportTest : public GLBaseTest {
protected:
    void SetUp() override {
        ASSERT_NO_FATAL_FAILURE(createWindow(glWinPar{.createHidden = true, .size = {16, 16}}));
        m_dir = std::filesystem::temp_directory_path() / "ara_AssimpExportTest";
        std::filesystem::create_directories(m_dir);
    }

    void TearDown() override {
        std::filesystem::remove_all(m_dir);
        GLBaseTest::TearDown();
    }

    template <typename T>
    static std::unique_ptr<ShaderBuffer<T>> makeBuffer(const std::vector<T>& data) {
        auto buf = std::make_unique<ShaderBuffer<T>>(data.size());
        std::ranges::copy(data, buf->map());
        buf->unmap();
        return buf;
    }

    /// exports a unit quad made of two triangles
    void exportQuad(const std::filesystem::path& file, const std::string& format) {
        const std::vector<custVec3> pos{{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
        const std::vector<custVec3> norm(4, custVec3{0, 0, 1});
        const std::vector<custVec3> tex{{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
        const std::vector<uint32_t> ind{0, 1, 2, 0, 2, 3};

        auto posBuf = makeBuffer(pos), normBuf = makeBuffer(norm), texBuf = makeBuffer(tex);
        auto indBuf = makeBuffer(ind);
        AssimpExport exp;
        exp.singleMeshExport(4, 6, posBuf.get(), normBuf.get(), texBuf.get(), indBuf.get(), file.string(), format);
        EXPECT_EQ(postGLError(), GL_NO_ERROR);
    }

    std::filesystem::path m_dir;
};

TEST_F(AssimpExportTest, ExportedMeshCanBeReimported) {
    for (const std::string format : {"obj", "ply", "stl"}) {
        const auto file = m_dir / ("quad." + format);
        exportQuad(file, format);
        ASSERT_TRUE(std::filesystem::exists(file)) << format;

        Assimp::Importer imp;
        const auto       scene = imp.ReadFile(file.string(), aiProcess_JoinIdenticalVertices);
        ASSERT_TRUE(scene) << format << ": " << imp.GetErrorString();
        ASSERT_EQ(scene->mNumMeshes, 1u) << format;
        const auto mesh = scene->mMeshes[0];
        EXPECT_EQ(mesh->mNumFaces, 2u) << format;
        EXPECT_EQ(mesh->mNumVertices, 4u) << format;

        // all vertices lie on the unit quad's corners
        std::set<std::pair<float, float>> corners;
        for (unsigned i = 0; i < mesh->mNumVertices; i++) {
            EXPECT_EQ(mesh->mVertices[i].z, 0.f) << format;
            corners.emplace(mesh->mVertices[i].x, mesh->mVertices[i].y);
        }
        EXPECT_EQ(corners, (std::set<std::pair<float, float>>{{0, 0}, {1, 0}, {1, 1}, {0, 1}})) << format;
    }
}

TEST_F(AssimpExportTest, UnknownFormatWritesNothing) {
    const auto file = m_dir / "quad.xyz";
    exportQuad(file, "notAFormat");
    EXPECT_FALSE(std::filesystem::exists(file));
}

}  // namespace ara::GLBaseUnitTest::AssimpExportTest

#endif
