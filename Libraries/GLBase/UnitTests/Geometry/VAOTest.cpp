#include "GeometryTestCommon.h"

namespace ara::GLBaseUnitTest::VAOTest {

using namespace Geometry;
using VAOTest = GLBaseTest;

// a triangle left of x = 0, containing (-0.5, 0)
static constexpr std::array<GLfloat, 12> kTriPos = {-1, -1, 0, 1, 0, -1, 0, 1, 0, 3, 0, 1};

TEST_F(VAOTest, ParsesFormat) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    VAO vao("position:4f,normal:3f,texCoord:2f,color:4f", GL_STATIC_DRAW);
    EXPECT_TRUE(vao.isInited());
    EXPECT_NE(vao.getVAOId(), 0u);

    auto& attr = *vao.getAttributes();
    ASSERT_EQ(attr.size(), 4u);
    const std::array<std::pair<std::string, int>, 4> expected{{{"position", 4}, {"normal", 3}, {"texCoord", 2}, {"color", 4}}};
    for (size_t i = 0; i < attr.size(); i++) {
        EXPECT_EQ(attr[i].getName(), expected[i].first);
        EXPECT_EQ(attr[i].size, expected[i].second);
        EXPECT_EQ(attr[i].location, static_cast<GLsizei>(i));
        EXPECT_EQ(attr[i].type, static_cast<GLenum>(GL_FLOAT));
    }
    EXPECT_NE(vao.getVBO(CoordType::Position), 0u);
    EXPECT_NE(vao.getVBO(CoordType::Color), 0u);
    EXPECT_EQ(vao.getVBO(CoordType::TexCoordMod), 0u);  // not in the format
}

TEST_F(VAOTest, UploadAndResize) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    VAO vao("position:4f", GL_STATIC_DRAW);
    vao.upload(CoordType::Position, kTriPos.data(), 3);
    EXPECT_EQ(vao.getNrVertices(), 3);
    EXPECT_EQ(readBuffer(vao.getVBO(CoordType::Position), 12), std::vector<GLfloat>(kTriPos.begin(), kTriPos.end()));

    vao.resize(10);
    EXPECT_EQ(vao.getNrVertices(), 10);
    EXPECT_EQ(bufferSize(vao.getVBO(CoordType::Position)), 10 * 4 * 4);

    const GLuint ind[3] = {2, 1, 0};
    vao.setElemIndices(3, ind);
    EXPECT_EQ(vao.getNrIndices(), 3u);
    EXPECT_EQ(readIndices(vao), (std::vector<GLuint>{2, 1, 0}));
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(VAOTest, DrawWithStaticColor) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;
    VAO             vao("position:4f,color:4f", GL_STATIC_DRAW);
    vao.upload(CoordType::Position, kTriPos.data(), 3);
    vao.setStaticColor(glm::vec4{0.f, 1.f, 0.f, 1.f});

    renderWith(shCol, [&] { vao.draw(GL_TRIANGLES); });
    EXPECT_EQ(pixelAtNdc(-0.5f, 0.f), kGreenPx);
    EXPECT_EQ(pixelAtNdc(0.5f, 0.f), kBlackPx);

    // same with indices
    const GLuint ind[3] = {0, 1, 2};
    vao.setElemIndices(3, ind);
    renderWith(shCol, [&] { vao.drawElements(GL_TRIANGLES); });
    EXPECT_EQ(pixelAtNdc(-0.5f, 0.f), kGreenPx);
}

TEST_F(VAOTest, UploadMeshWithShortIndices) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    ShaderCollector shCol;

    // a quad covering the upper half, defined by 4 vertices and 6 GLushort indices
    Mesh    mesh("position:3f");
    GLfloat pos[12] = {-1, 0, 0, 1, 0, 0, 1, 1, 0, -1, 1, 0};
    GLushort ind[6] = {0, 1, 2, 2, 3, 0};
    mesh.push_back_positions(pos, 12);
    mesh.push_back_indices(ind, 6);
    mesh.setStaticColor(0.f, 0.f, 1.f, 1.f);

    VAO vao("position:3f,color:4f", GL_STATIC_DRAW);
    vao.uploadMesh(&mesh);
    EXPECT_EQ(vao.getNrVertices(), 4);
    EXPECT_EQ(vao.getNrIndices(), 6u);
    EXPECT_EQ(readBuffer<GLushort>(vao.getElementBuffer(), 6, GL_ELEMENT_ARRAY_BUFFER),
              (std::vector<GLushort>{0, 1, 2, 2, 3, 0}));

    renderWith(shCol, [&] { vao.drawElements(GL_TRIANGLES); });
    EXPECT_EQ(pixelAtNdc(0.f, 0.5f), kBluePx);
    EXPECT_EQ(pixelAtNdc(0.f, -0.5f), kBlackPx);
}

/// addExtBuffer() for an attribute that isn't in the format yet adds it (it used to dereference nullptr)
TEST_F(VAOTest, AddExtBufferForNewAttribute) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    VAO vao("position:4f", GL_STATIC_DRAW);

    GLuint buf = 0;
    glGenBuffers(1, &buf);
    vao.addExtBuffer(CoordType::Normal, buf);

    auto& attr = *vao.getAttributes();
    ASSERT_EQ(attr.size(), 2u);
    EXPECT_EQ(attr.back().getName(), "normal");
    EXPECT_EQ(attr.back().location, static_cast<GLsizei>(toType(CoordType::Normal)));
    EXPECT_EQ(vao.getVBO(CoordType::Normal), buf);

    vao.addExtBuffer(CoordType::Normal, buf);  // found by name now, no second attribute
    EXPECT_EQ(attr.size(), 2u);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
    glDeleteBuffers(1, &buf);
}

TEST_F(VAOTest, Remove) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    VAO vao("position:4f", GL_STATIC_DRAW);
    vao.upload(CoordType::Position, kTriPos.data(), 3);
    const GLuint vbo = vao.getVBO(CoordType::Position);
    vao.remove();
    EXPECT_FALSE(vao.isInited());
    EXPECT_EQ(vao.getNrVertices(), 0);
    EXPECT_FALSE(glIsBuffer(vbo));
}

// bug: getMapBuffer() maps m_nrVertices bytes instead of the whole attribute buffer
TEST_F(VAOTest, DISABLED_MapBufferCoversAllVertices) {
    ASSERT_NO_FATAL_FAILURE(createWindow(kWinSize));
    VAO vao("position:4f", GL_DYNAMIC_DRAW);
    vao.upload(CoordType::Position, kTriPos.data(), 3);
    ASSERT_NE(vao.getMapBuffer(CoordType::Position), nullptr);
    GLint64 len = 0;
    glGetBufferParameteri64v(GL_ARRAY_BUFFER, GL_BUFFER_MAP_LENGTH, &len);
    VAO::unMapBuffer();
    EXPECT_EQ(len, 3 * 4 * 4);
}

}  // namespace ara::GLBaseUnitTest::VAOTest
