#include "GLBaseUnitTestCommon.h"

#include <fstream>

namespace ara::GLBaseUnitTest::ShadersTest {

using ShadersTest = GLBaseTest;

const std::string kHdr = "#version 430\n";

const std::string kVert = kHdr + R"(
layout(location = 0) in vec4 position;
uniform mat4 m_pvm;
void main() { gl_Position = m_pvm * position; })";

const std::string kColFrag = kHdr + R"(
uniform vec4 col;
layout(location = 0) out vec4 fragColor;
void main() { fragColor = col; })";

GLint linkStatus(GLuint prog) {
    GLint status = GL_FALSE;
    glGetProgramiv(prog, GL_LINK_STATUS, &status);
    return status;
}

/// draws a full screen quad with the given shader and returns the center pixel
Rgba drawAndRead(Shaders& shader, const glm::ivec2& size) {
    const auto quad = makeQuad();
    beginFrame(size);
    drawQuad(*quad, &shader);
    return readPixel(size / 2);
}

TEST_F(ShadersTest, CompileLinkAndRenderFromSource) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    Shaders shader(kVert, kColFrag, false);
    shader.link();
    ASSERT_EQ(linkStatus(shader.getProgram()), GL_TRUE);

    for (const auto& [col, px] : std::vector<std::pair<glm::vec4, Rgba>>{{{1, 0, 0, 1}, kRedPx}, {{0, 1, 1, 1}, kCyanPx}}) {
        shader.begin();
        shader.setUniform4f("col", col.r, col.g, col.b, col.a);
        EXPECT_EQ(drawAndRead(shader, winSize()), px);
    }
    // setting an unknown uniform is ignored
    shader.setUniform1f("doesNotExist", 1.f);
    EXPECT_EQ(shader.getLoc("doesNotExist"), -1);
    EXPECT_GE(shader.getLoc("col"), 0);
    Shaders::end();
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(ShadersTest, CompileErrorFailsLink) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    Shaders shader(kVert, kHdr + "void main() { this is not glsl; }", false);
    shader.link();
    EXPECT_NE(linkStatus(shader.getProgram()), GL_TRUE);


    // a link error: the fragment shader calls an undefined function
    Shaders linkErr(kVert, kHdr + "vec4 undefinedFunc(); out vec4 c; void main() { c = undefinedFunc(); }", false);
    linkErr.link();
    EXPECT_NE(linkStatus(linkErr.getProgram()), GL_TRUE);
}

TEST_F(ShadersTest, ReadFromFile) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    const std::filesystem::path vertPath = "ShadersTest.vert", fragPath = "ShadersTest.frag";
    std::ofstream(vertPath) << kVert;
    std::ofstream(fragPath) << kHdr + "out vec4 c; void main() { c = vec4(0.0, 1.0, 0.0, 1.0); }";

    Shaders shader(vertPath.string(), fragPath.string(), true);
    shader.link();
    ASSERT_EQ(linkStatus(shader.getProgram()), GL_TRUE);
    EXPECT_EQ(drawAndRead(shader, winSize()), kGreenPx);

    // missing files result in a program that doesn't link
    Shaders missing("does_not_exist.vert", "does_not_exist.frag", true);
    missing.link();
    EXPECT_NE(linkStatus(missing.getProgram()), GL_TRUE);
}

// NOTE: addVertSrc()/addFragSrc()/... and getUniformLocation() can't be tested: they (or pathToResources() which they
// call) are defined `inline` in Shaders.cpp, so calling them from outside Shaders.cpp fails to link (library bug)

TEST_F(ShadersTest, GeometryShader) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    // the geometry shader passes the triangles through and colors them
    const std::string geom = kHdr + R"(
layout(triangles) in;
layout(triangle_strip, max_vertices = 3) out;
out vec4 gCol;
void main() {
    for (int i = 0; i < 3; i++) { gCol = vec4(1.0, 0.0, 1.0, 1.0); gl_Position = gl_in[i].gl_Position; EmitVertex(); }
    EndPrimitive();
})";
    Shaders shader(kVert, geom, kHdr + "in vec4 gCol; out vec4 c; void main() { c = gCol; }", false);
    shader.link();
    ASSERT_EQ(linkStatus(shader.getProgram()), GL_TRUE);
    EXPECT_EQ(drawAndRead(shader, winSize()), kMagentaPx);
}

TEST_F(ShadersTest, UniformSetters) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    // all uniforms are used, so that none of them gets optimized away
    const std::string frag = kHdr + R"(
uniform float f1; uniform vec2 f2; uniform vec3 f3; uniform vec4 f4;
uniform int i1; uniform ivec2 i2; uniform ivec3 i3; uniform ivec4 i4;
uniform uint u1; uniform uvec2 u2; uniform uvec3 u3; uniform uvec4 u4;
uniform float fa[2]; uniform mat3 m3; uniform mat4 m4;
out vec4 c;
void main() {
    c = vec4(f1 + f2.x + f3.x + f4.x + float(i1 + i2.x + i3.x + i4.x) + float(u1 + u2.x + u3.x + u4.x) + fa[1]
             + m3[0][0] + m4[0][0]);
})";
    Shaders sh(kVert, frag, false);
    sh.link();
    ASSERT_EQ(linkStatus(sh.getProgram()), GL_TRUE);
    sh.begin();
    const auto prog = sh.getProgram();

    auto getF = [&](const char* name, int n) {
        std::vector<GLfloat> v(n);
        glGetUniformfv(prog, glGetUniformLocation(prog, name), v.data());
        return v;
    };
    auto getI = [&](const char* name, int n) {
        std::vector<GLint> v(n);
        glGetUniformiv(prog, glGetUniformLocation(prog, name), v.data());
        return v;
    };
    auto getU = [&](const char* name, int n) {
        std::vector<GLuint> v(n);
        glGetUniformuiv(prog, glGetUniformLocation(prog, name), v.data());
        return v;
    };

    sh.setUniform1f("f1", 1.5f);
    sh.setUniform2f("f2", 1.f, 2.f);
    sh.setUniform3f("f3", 1.f, 2.f, 3.f);
    sh.setUniform4f("f4", 1.f, 2.f, 3.f, 4.f);
    EXPECT_EQ(getF("f1", 1), (std::vector<GLfloat>{1.5f}));
    EXPECT_EQ(getF("f2", 2), (std::vector<GLfloat>{1.f, 2.f}));
    EXPECT_EQ(getF("f3", 3), (std::vector<GLfloat>{1.f, 2.f, 3.f}));
    EXPECT_EQ(getF("f4", 4), (std::vector<GLfloat>{1.f, 2.f, 3.f, 4.f}));

    sh.setUniform1i("i1", -1);
    sh.setUniform2i("i2", -1, 2);
    sh.setUniform3i("i3", -1, 2, 3);
    sh.setUniform4i("i4", -1, 2, 3, 4);
    EXPECT_EQ(getI("i1", 1), (std::vector<GLint>{-1}));
    EXPECT_EQ(getI("i2", 2), (std::vector<GLint>{-1, 2}));
    EXPECT_EQ(getI("i3", 3), (std::vector<GLint>{-1, 2, 3}));
    EXPECT_EQ(getI("i4", 4), (std::vector<GLint>{-1, 2, 3, 4}));

    sh.setUniform1ui("u1", 7u);
    sh.setUniform2ui("u2", 7u, 8u);
    sh.setUniform3ui("u3", 7u, 8u, 9u);
    sh.setUniform4ui("u4", 7u, 8u, 9u, 10u);
    EXPECT_EQ(getU("u1", 1), (std::vector<GLuint>{7u}));
    EXPECT_EQ(getU("u2", 2), (std::vector<GLuint>{7u, 8u}));
    EXPECT_EQ(getU("u3", 3), (std::vector<GLuint>{7u, 8u, 9u}));
    EXPECT_EQ(getU("u4", 4), (std::vector<GLuint>{7u, 8u, 9u, 10u}));

    // vector variants
    std::array<int, 4>   iv{5, 6, 7, 8};
    std::array<float, 4> fv{0.5f, 0.25f, 0.125f, 2.f};
    sh.setUniform1iv("i1", iv.data());
    sh.setUniform2iv("i2", iv.data());
    sh.setUniform3iv("i3", iv.data());
    sh.setUniform4iv("i4", iv.data());
    EXPECT_EQ(getI("i1", 1), (std::vector<GLint>{5}));
    EXPECT_EQ(getI("i2", 2), (std::vector<GLint>{5, 6}));
    EXPECT_EQ(getI("i3", 3), (std::vector<GLint>{5, 6, 7}));
    EXPECT_EQ(getI("i4", 4), (std::vector<GLint>(iv.begin(), iv.end())));
    sh.setUniform2fv("f2", fv.data());
    sh.setUniform3fv("f3", fv.data());
    sh.setUniform4fv("f4", fv.data());
    EXPECT_EQ(getF("f2", 2), (std::vector<GLfloat>{0.5f, 0.25f}));
    EXPECT_EQ(getF("f3", 3), (std::vector<GLfloat>{0.5f, 0.25f, 0.125f}));
    EXPECT_EQ(getF("f4", 4), (std::vector<GLfloat>(fv.begin(), fv.end())));
    sh.setUniform1fv("fa", fv.data(), 2);
    EXPECT_EQ(getF("fa[1]", 1), (std::vector<GLfloat>{0.25f}));

    // matrices
    glm::mat3 m3(2.f);
    glm::mat4 m4 = glm::translate(glm::mat4(1.f), glm::vec3{1.f, 2.f, 3.f});
    sh.setUniformMatrix3fv("m3", &m3[0][0]);
    sh.setUniformMatrix4fv("m4", &m4[0][0]);
    EXPECT_EQ(getF("m3", 9), std::vector<GLfloat>(&m3[0][0], &m3[0][0] + 9));
    EXPECT_EQ(getF("m4", 16), std::vector<GLfloat>(&m4[0][0], &m4[0][0] + 16));
    sh.setIdentMatrix4fv("m4");
    const glm::mat4 ident(1.f);
    EXPECT_EQ(getF("m4", 16), std::vector<GLfloat>(&ident[0][0], &ident[0][0] + 16));
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(ShadersTest, ComputeShader) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    const std::string comp = kHdr + R"(
layout(local_size_x = 4) in;
layout(std430, binding = 0) buffer Out { uint v[]; };
uniform uint offs;
void main() { v[gl_GlobalInvocationID.x] = gl_GlobalInvocationID.x * 2u + offs; })";
    Shaders shader(comp, false);
    ASSERT_EQ(linkStatus(shader.getProgram()), GL_TRUE);

    GLuint buf = 0;
    glGenBuffers(1, &buf);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf);
    glBufferData(GL_SHADER_STORAGE_BUFFER, 8 * sizeof(GLuint), nullptr, GL_DYNAMIC_READ);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buf);

    shader.begin();
    shader.setUniform1ui("offs", 100u);
    glDispatchCompute(2, 1, 1);
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    Shaders::end();

    std::array<GLuint, 8> res{};
    glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(res), res.data());
    for (GLuint i = 0; i < res.size(); i++) {
        EXPECT_EQ(res[i], i * 2 + 100) << i;
    }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    glDeleteBuffers(1, &buf);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(ShadersTest, DestructorDeletesProgram) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    GLuint prog = 0;
    {
        Shaders shader(kVert, kColFrag, false);
        shader.link();
        prog = shader.getProgram();
        EXPECT_TRUE(glIsProgram(prog));
    }
    EXPECT_FALSE(glIsProgram(prog));
}

}  // namespace ara::GLBaseUnitTest::ShadersTest
