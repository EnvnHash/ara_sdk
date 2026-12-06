#include "GLBaseUnitTestCommon.h"
#include <Utils/TFO.h>

namespace ara::GLBaseUnitTest::TFOTest {

using TFOTest = GLBaseTest;

constexpr int kBufSize = 16;

GLint64 bufferSize(GLuint buf) {
    GLint64 size = 0;
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    glGetBufferParameteri64v(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &size);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return size;
}

TEST_F(TFOTest, InitCreatesBuffers) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    TFO tfo(kBufSize, {"rec_position", "rec_texCoord"});
    EXPECT_NE(tfo.getId(), 0u);
    EXPECT_NE(tfo.getVao(), 0u);
    EXPECT_EQ(tfo.getBufSize(), static_cast<GLuint>(kBufSize));

    for (auto ct : {CoordType::Position, CoordType::TexCoord}) {
        SCOPED_TRACE(static_cast<int>(ct));
        EXPECT_NE(tfo.getTFOBuf(ct), 0u);
        EXPECT_EQ(tfo.getTFOBufFragSize(ct), 4u);
        EXPECT_EQ(tfo.getTFOBufSize(ct), static_cast<GLuint>(kBufSize));
        EXPECT_EQ(bufferSize(tfo.getTFOBuf(ct)), static_cast<GLint64>(kBufSize * 4 * sizeof(float)));
    }
    EXPECT_NE(tfo.getTFOBuf(CoordType::Position), tfo.getTFOBuf(CoordType::TexCoord));
    EXPECT_TRUE(glIsTexture(tfo.getTbo(CoordType::Position)));

    // not recorded attributes
    EXPECT_EQ(tfo.getTFOBuf(CoordType::Color), 0u);
    EXPECT_EQ(tfo.getTFOBufSize(CoordType::Color), 0u);
    EXPECT_EQ(tfo.getTFOBufFragSize(CoordType::Color), 0u);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(TFOTest, RecordsVertexShaderOutput) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    TFO tfo(kBufSize, {"rec_position"});

    const auto hdr = ShaderCollector::getShaderHeader();
    Shaders    shader(hdr + R"(
out vec4 rec_position;
uniform float offs;
void main() { rec_position = vec4(float(gl_VertexID), offs, 0.0, 1.0); gl_Position = vec4(0.0); })",
                      hdr + "out vec4 c; void main() { c = vec4(1.0); }", false);
    const std::vector<std::string> varyings{"rec_position"};
    TFO::setVaryingsToRecord(&varyings, shader.getProgram());
    shader.link();

    GLuint vao = 0;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glEnable(GL_RASTERIZER_DISCARD);
    tfo.bind();
    shader.begin();
    shader.setUniform1f("offs", 0.5f);
    tfo.begin(GL_POINTS);
    glDrawArrays(GL_POINTS, 0, 5);
    TFO::end();
    TFO::unbind();
    glDisable(GL_RASTERIZER_DISCARD);
    glBindVertexArray(0);
    glDeleteVertexArrays(1, &vao);
    EXPECT_EQ(tfo.getLastMode(), static_cast<GLenum>(GL_POINTS));

    std::array<glm::vec4, 5> res{};
    glBindBuffer(GL_ARRAY_BUFFER, tfo.getTFOBuf(CoordType::Position));
    glGetBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(res), res.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    for (int i = 0; i < 5; i++) {
        EXPECT_EQ(res[i], glm::vec4(static_cast<float>(i), 0.5f, 0.f, 1.f)) << i;
    }
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(TFOTest, CountersAndObjectOffsets) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    TFO tfo(kBufSize, {"rec_position"});

    tfo.incCounters(3);
    tfo.incCounters(2);
    EXPECT_EQ(tfo.getRecVertOffs(), 5u);
    EXPECT_EQ(tfo.getTotalPrimWritten(), 5u);
    using Offs = std::vector<std::pair<uint32_t, uint32_t>>;
    EXPECT_EQ(*tfo.getObjOffsets(), (Offs{{0, 3}, {3, 2}}));

    tfo.decCounters(2);
    EXPECT_EQ(tfo.getRecVertOffs(), 3u);
    EXPECT_EQ(tfo.getTotalPrimWritten(), 3u);
    tfo.incRecVertOffs(4);
    EXPECT_EQ(tfo.getRecVertOffs(), 7u);
    tfo.setRecVertOffs(1);
    EXPECT_EQ(tfo.getRecVertOffs(), 1u);

    tfo.addTexture(0, 5, GL_TEXTURE_2D, "a");
    tfo.addTexture(1, 6, GL_TEXTURE_3D, "b");
    tfo.addTexture(0, 7, GL_TEXTURE_2D, "c");  // replaces unit 0
    ASSERT_EQ(tfo.m_textures.size(), 2u);
    EXPECT_EQ(tfo.m_textures[0].texNr, 7);
    EXPECT_EQ(tfo.m_textures[0].name, "c");

    // bind(true) resets all counters, offsets and textures
    tfo.bind(false);
    EXPECT_EQ(tfo.getTotalPrimWritten(), 3u);
    tfo.bind(true);
    TFO::unbind();
    EXPECT_EQ(tfo.getRecVertOffs(), 0u);
    EXPECT_EQ(tfo.getTotalPrimWritten(), 0u);
    EXPECT_TRUE(tfo.getObjOffsets()->empty());
    EXPECT_TRUE(tfo.m_textures.empty());
}

TEST_F(TFOTest, BlendAndDepthStateRecall) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    TFO tfo(kBufSize, {"rec_position"});

    tfo.setBlendMode(GL_ONE, GL_ZERO);
    tfo.recallBlendMode();
    GLint src = 0, dst = 0;
    glGetIntegerv(GL_BLEND_SRC_RGB, &src);
    glGetIntegerv(GL_BLEND_DST_RGB, &dst);
    EXPECT_EQ(src, GL_ONE);
    EXPECT_EQ(dst, GL_ZERO);

    tfo.disableDepthTest();
    tfo.recallDepthTestState();
    EXPECT_FALSE(glIsEnabled(GL_DEPTH_TEST));
    tfo.enableDepthTest();
    tfo.recallDepthTestState();
    EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
    glDisable(GL_DEPTH_TEST);

    std::array<glm::vec4, MAX_NUM_COL_SCENE> cols{};
    for (int i = 0; i < MAX_NUM_COL_SCENE; i++) {
        cols[i] = glm::vec4(static_cast<float>(i));
    }
    EXPECT_EQ(tfo.getColor(1), glm::vec4(0.f, 0.f, 0.f, 1.f));
    tfo.setSceneNodeColors(cols.data());
    EXPECT_EQ(tfo.getColor(1), glm::vec4(1.f));
}

TEST_F(TFOTest, DefaultConstructorRecordsStdAttributes) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    TFO tfo;
    EXPECT_EQ(tfo.getBufSize(), 524288u);
    for (int i = 0; i < MAX_SEP_REC_BUFS; i++) {
        EXPECT_NE(tfo.getTFOBuf(static_cast<CoordType>(i)), 0u) << i;
    }
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

// BUG: resizeTFOBuf() binds the buffer to GL_ARRAY_BUFFER but calls glBufferData on GL_TRANSFORM_FEEDBACK_BUFFER,
// so it resizes whatever buffer is bound there (the last attribute's buffer) instead of the requested one
TEST_F(TFOTest, DISABLED_ResizeTFOBufResizesRequestedBuffer) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    TFO tfo(kBufSize, {"rec_position", "rec_texCoord"});
    tfo.resizeTFOBuf(CoordType::Position, 100);
    EXPECT_EQ(tfo.getTFOBufSize(CoordType::Position), 100u);
    EXPECT_EQ(bufferSize(tfo.getTFOBuf(CoordType::Position)), static_cast<GLint64>(100 * 4 * sizeof(float)));
    EXPECT_EQ(bufferSize(tfo.getTFOBuf(CoordType::TexCoord)), static_cast<GLint64>(kBufSize * 4 * sizeof(float)));
}

// BUG: getTbo() indexes the texture buffer array by CoordType instead of by the position of the attribute in the
// recorded parameter list, so it reads out of bounds / returns the wrong texture for all but leading attributes
TEST_F(TFOTest, DISABLED_GetTboForSecondAttribute) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    TFO tfo(kBufSize, {"rec_position", "rec_texCoord"});
    EXPECT_TRUE(glIsTexture(tfo.getTbo(CoordType::TexCoord)));
    EXPECT_NE(tfo.getTbo(CoordType::TexCoord), tfo.getTbo(CoordType::Position));
}

// BUG: the destructor deletes the texture buffer textures (m_tbos) with glDeleteBuffers instead of glDeleteTextures,
// leaking them
TEST_F(TFOTest, DISABLED_DestructorDeletesTextures) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLuint tbo = 0;
    {
        TFO tfo(kBufSize, {"rec_position"});
        tbo = tfo.getTbo(CoordType::Position);
        EXPECT_TRUE(glIsTexture(tbo));
    }
    EXPECT_FALSE(glIsTexture(tbo));
}

// BUG: setVaryingsToRecord() reinterpret_casts a std::vector<std::string> to const GLchar* const*, which only works
// by accident for a single name with libstdc++ (pointer is the first member of std::string). With two names GL
// reads garbage (likely crashes)
TEST_F(TFOTest, DISABLED_RecordTwoVaryings) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    TFO        tfo(kBufSize, {"rec_position", "rec_texCoord"});
    const auto hdr = ShaderCollector::getShaderHeader();
    Shaders    shader(hdr + R"(
out vec4 rec_position; out vec4 rec_texCoord;
void main() { rec_position = vec4(1.0); rec_texCoord = vec4(2.0); gl_Position = vec4(0.0); })",
                      hdr + "out vec4 c; void main() { c = vec4(1.0); }", false);
    const std::vector<std::string> varyings{"rec_position", "rec_texCoord"};
    TFO::setVaryingsToRecord(&varyings, shader.getProgram());
    shader.link();
    GLint nrVaryings = 0;
    glGetProgramiv(shader.getProgram(), GL_TRANSFORM_FEEDBACK_VARYINGS, &nrVaryings);
    EXPECT_EQ(nrVaryings, 2);
}

}  // namespace ara::GLBaseUnitTest::TFOTest
