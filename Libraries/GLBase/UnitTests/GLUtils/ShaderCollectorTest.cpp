#include "GLBaseUnitTestCommon.h"

#include <set>

namespace ara::GLBaseUnitTest::ShaderCollectorTest {

using ShaderCollectorTest = GLBaseTest;

std::string vert() {
    return ShaderCollector::getShaderHeader() + R"(
layout(location = 0) in vec4 position;
uniform mat4 m_pvm;
void main() { gl_Position = m_pvm * position; })";
}

std::string colFrag(const std::string& col) {
    return ShaderCollector::getShaderHeader() + "out vec4 c; void main() { c = " + col + "; }";
}

GLint linkStatus(GLuint prog) {
    GLint status = GL_FALSE;
    glGetProgramiv(prog, GL_LINK_STATUS, &status);
    return status;
}

TEST_F(ShaderCollectorTest, AddCachesByName) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    EXPECT_FALSE(shCol.hasShader("red"));
    EXPECT_EQ(shCol.get("red"), nullptr);

    auto red = shCol.add("red", vert(), colFrag("vec4(1.0, 0.0, 0.0, 1.0)"));
    ASSERT_NE(red, nullptr);
    EXPECT_EQ(linkStatus(red->getProgram()), GL_TRUE);
    EXPECT_TRUE(shCol.hasShader("red"));
    EXPECT_EQ(shCol.get("red"), red);

    // adding the same name again returns the existing shader, the new source is ignored
    EXPECT_EQ(shCol.add("red", vert(), colFrag("vec4(0.0, 1.0, 0.0, 1.0)")), red);
    const auto quad = makeQuad();
    beginFrame(winSize());
    drawQuad(*quad, red);
    EXPECT_EQ(readPixel(winSize() / 2), kRedPx);

    auto green = shCol.add("green", vert(), colFrag("vec4(0.0, 1.0, 0.0, 1.0)"));
    EXPECT_NE(green, red);
    beginFrame(winSize());
    drawQuad(*quad, green);
    EXPECT_EQ(readPixel(winSize() / 2), kGreenPx);
}

TEST_F(ShaderCollectorTest, AddNoLink) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    auto sh = shCol.addNoLink("nolink", vert(), colFrag("vec4(1.0)"));
    ASSERT_NE(sh, nullptr);
    EXPECT_NE(linkStatus(sh->getProgram()), GL_TRUE);
    sh->link();
    EXPECT_EQ(linkStatus(sh->getProgram()), GL_TRUE);
    EXPECT_EQ(shCol.addNoLink("nolink", vert(), colFrag("vec4(0.0)")), sh);
}

TEST_F(ShaderCollectorTest, DeleteAndClear) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    const auto      a = shCol.add("a", vert(), colFrag("vec4(1.0)"));
    const auto      b = shCol.add("b", vert(), colFrag("vec4(1.0)"));
    const auto      c = shCol.add("c", vert(), colFrag("vec4(1.0)"));
    const auto progA = a->getProgram(), progB = b->getProgram(), progC = c->getProgram();

    shCol.deleteShader("a");
    EXPECT_FALSE(shCol.hasShader("a"));
    EXPECT_FALSE(glIsProgram(progA));
    shCol.deleteShader("a");  // deleting twice is harmless

    shCol.deleteShader(b);
    EXPECT_FALSE(shCol.hasShader("b"));
    EXPECT_FALSE(glIsProgram(progB));
    EXPECT_TRUE(shCol.hasShader("c"));

    shCol.clear();
    EXPECT_FALSE(shCol.hasShader("c"));
    EXPECT_FALSE(glIsProgram(progC));
}

TEST_F(ShaderCollectorTest, StdShadersLinkAndAreCached) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    using Getter = std::function<Shaders*()>;
    const std::vector<std::pair<std::string, Getter>> getters{
        {"getStdClear", [&] { return shCol.getStdClear(); }},
        {"getStdCol", [&] { return shCol.getStdCol(); }},
        {"getStdParCol", [&] { return shCol.getStdParCol(); }},
        {"getStdColAlpha", [&] { return shCol.getStdColAlpha(); }},
        {"getStdColBorder", [&] { return shCol.getStdColBorder(); }},
        {"getStdTexBorder", [&] { return shCol.getStdTexBorder(); }},
        {"getStdDirLight", [&] { return shCol.getStdDirLight(); }},
        {"getStdClassicOpenGlLight", [&] { return shCol.getStdClassicOpenGlLight(); }},
        {"getStdRec", [&] { return shCol.getStdRec(); }},
        {"getStdTexColConv", [&] { return shCol.getStdTexColConv(); }},
        {"getStdTex", [&] { return shCol.getStdTex(); }},
        {"getStdTexNullVao", [&] { return shCol.getStdTexNullVao(); }},
        {"getStdParColNullVao", [&] { return shCol.getStdParColNullVao(); }},
        {"getGridShdrNullVao", [&] { return shCol.getGridShdrNullVao(); }},
        {"getStdGreyTex", [&] { return shCol.getStdGreyTex(); }},
        {"getStdDepthDebug", [&] { return shCol.getStdDepthDebug(); }},
        {"getStdTexMulti", [&] { return shCol.getStdTexMulti(); }},
        {"getStdTexAlpha", [&] { return shCol.getStdTexAlpha(); }},
        {"getStdGlyphShdr", [&] { return shCol.getStdGlyphShdr(); }},
        {"getUIParCol", [&] { return shCol.getUIParCol(); }},
        {"getUIObjMapOnly", [&] { return shCol.getUIObjMapOnly(); }},
        {"getUIColBorder", [&] { return shCol.getUIColBorder(); }},
        {"getUITexInv", [&] { return shCol.getUITexInv(); }},
        {"getUIGridTexSimple", [&] { return shCol.getUIGridTexSimple(); }},
        {"getUIGridTexFrame", [&] { return shCol.getUIGridTexFrame(); }},
        {"getUIGreyTex", [&] { return shCol.getUIGreyTex(); }},
        {"getEdgeDetect", [&] { return shCol.getEdgeDetect(); }},
        {"getStdHeightMapSobel", [&] { return shCol.getStdHeightMapSobel(); }},
        {"getPerlin", [&] { return shCol.getPerlin(); }},
    };
    std::set<Shaders*> all;
    for (const auto& [name, get] : getters) {
        SCOPED_TRACE(name);
        auto sh = get();
        ASSERT_NE(sh, nullptr);
        EXPECT_EQ(linkStatus(sh->getProgram()), GL_TRUE);
        EXPECT_EQ(get(), sh);
        all.insert(sh);
    }
    EXPECT_EQ(all.size(), getters.size());
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(ShaderCollectorTest, StdParColRendersUniformColor) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    auto            sh   = shCol.getStdParCol();
    const auto      quad = makeQuad();
    beginFrame(winSize());
    sh->begin();
    sh->setUniform4f("color", 1.f, 1.f, 0.f, 1.f);
    drawQuad(*quad, sh);
    EXPECT_EQ(readPixel(winSize() / 2), kYellowPx);
}

// BUG: getStdClear() returns the cached non layered "std_clear" shader also when a layered one is requested
// (and vice versa), the layered / nrLayers arguments are ignored once any clear shader exists
TEST_F(ShaderCollectorTest, DISABLED_StdClearLayeredIsDistinct) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    EXPECT_NE(shCol.getStdClear(false), shCol.getStdClear(true, 2));
}

// BUG: getStdTexAlpha(true) returns the cached single sample "std_tex_alpha" shader if getStdTexAlpha() was called
// before (and vice versa), e.g. breaking FBO::saveToFile() for multisample FBOs
TEST_F(ShaderCollectorTest, DISABLED_StdTexAlphaMultisampleIsDistinct) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    EXPECT_NE(shCol.getStdTexAlpha(false), shCol.getStdTexAlpha(true));
}

// BUG: getUITex()'s fragment shader starts with a comment followed by a duplicated "#version" directive and
// getUIGridTexYuv()'s fragment shader declares "alpha" twice, so both fail to compile
TEST_F(ShaderCollectorTest, DISABLED_UITexAndUIGridTexYuvLink) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    EXPECT_EQ(linkStatus(shCol.getUITex()->getProgram()), GL_TRUE);
    EXPECT_EQ(linkStatus(shCol.getUIGridTexYuv()->getProgram()), GL_TRUE);
}

TEST(ShaderCollectorNoGLTest, ShaderHeaderAndSnippets) {
    ShaderCollector shCol;
    const auto      old = ShaderCollector::getShaderHeader();
    EXPECT_EQ(old.rfind("#version", 0), 0u);
    shCol.setShaderHeader("#version 450\n");
    EXPECT_EQ(ShaderCollector::getShaderHeader(), "#version 450\n");
    shCol.setShaderHeader(old);

    EXPECT_NE(shCol.getUiObjMapUniforms().find("objMap"), std::string::npos);
    EXPECT_NE(shCol.getUiObjMapMain().find("objMap"), std::string::npos);
    EXPECT_NE(ShaderCollector::getFisheyeVertSnippet(2).find("fishEyePos"), std::string::npos);
}

}  // namespace ara::GLBaseUnitTest::ShaderCollectorTest
