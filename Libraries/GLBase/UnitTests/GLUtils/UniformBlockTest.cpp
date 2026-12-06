#include "GLBaseUnitTestCommon.h"
#include <Utils/UniformBlock.h>

namespace ara::GLBaseUnitTest::UniformBlockTest {

using UniformBlockTest = GLBaseTest;

std::string vert() {
    return ShaderCollector::getShaderHeader() + R"(
layout(location = 0) in vec4 position;
void main() { gl_Position = position; })";
}

/// fragment shader output = col * scale, green channel replaced by 1 if mode == 1
std::string frag() {
    return ShaderCollector::getShaderHeader() + R"(
layout(std140) uniform Params { vec4 col; float scale; int mode; };
out vec4 c;
void main() { c = vec4(col.rgb * scale, col.a); if (mode == 1) c.g = 1.0; })";
}

Rgba render(Shaders* sh, const glm::ivec2& size) {
    const auto quad = makeQuad();
    beginFrame(size);
    sh->begin();
    quad->draw();
    return readPixel(size / 2);
}

TEST_F(UniformBlockTest, ValuesVisibleInShader) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    auto            sh = shCol.add("ub", vert(), frag());

    UniformBlock ub(sh->getProgram(), "Params");
    ASSERT_TRUE(ub.isInited());
    EXPECT_EQ(ub.getProgram(), sh->getProgram());

    glm::vec4 col{1.f, 0.f, 1.f, 1.f};
    float     scale = 1.f;
    int       mode  = 0;
    ub.addVarName("col", &col[0], GL_FLOAT_VEC4);
    ub.addVarName("scale", &scale, GL_FLOAT);
    ub.addVarName("mode", &mode, GL_INT);
    EXPECT_EQ(ub.getValPairs()->size(), 3u);
    ub.update();
    ub.bind();
    EXPECT_EQ(render(sh, winSize()), kMagentaPx);

    // the block references the variables, update() uploads their current values
    scale = 0.5f;
    mode  = 1;
    ub.update();
    const auto px = render(sh, winSize());
    for (int c = 0; c < 4; c++) {
        EXPECT_NEAR(px[c], (Rgba{128, 255, 128, 255})[c], 1) << c;
    }

    // point a variable to a different source
    glm::vec4 otherCol{0.f, 0.f, 1.f, 1.f};
    ub.changeVarName("col", &otherCol[0], GL_FLOAT_VEC4);
    scale = 1.f;
    mode  = 0;
    ub.update();
    EXPECT_EQ(render(sh, winSize()), kBluePx);
    UniformBlock::unbind();
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(UniformBlockTest, VarManagement) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    auto            sh = shCol.add("ub", vert(), frag());
    UniformBlock    ub;
    EXPECT_FALSE(ub.isInited());
    ub.init(sh->getProgram(), "Params");
    EXPECT_TRUE(ub.isInited());

    float a = 1.f, b = 2.f;
    ub.addVarName("scale", &a, GL_FLOAT);
    ub.addVarName("scale", &b, GL_FLOAT);  // duplicate names are ignored
    ASSERT_EQ(ub.getValPairs()->size(), 1u);
    ASSERT_NE(ub.getVar("scale"), nullptr);
    EXPECT_EQ(ub.getVar("scale")->fVal, &a);
    EXPECT_EQ(ub.getVar("unknown"), nullptr);

    ub.changeVarName("scale", &b, GL_FLOAT);
    EXPECT_EQ(ub.getVar("scale")->fVal, &b);

    ub.removeGLResources();
    EXPECT_FALSE(ub.isInited());
}

TEST_F(UniformBlockTest, UnknownBlockIsNotInited) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    auto            sh = shCol.add("ub", vert(), frag());
    UniformBlock    ub(sh->getProgram(), "DoesNotExist");
    EXPECT_FALSE(ub.isInited());
}

// BUG: UniformBlock binds its buffer to the binding point with the number of the block index but never calls
// glUniformBlockBinding, so only blocks whose index happens to equal their (default 0) binding receive data
TEST_F(UniformBlockTest, DISABLED_TwoBlocksInOneProgram) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderCollector shCol;
    auto            sh = shCol.add("ub2", vert(), ShaderCollector::getShaderHeader() + R"(
layout(std140) uniform BlockA { vec4 colA; };
layout(std140) uniform BlockB { vec4 colB; };
out vec4 c;
void main() { c = colA + colB; })");

    glm::vec4    colA{1.f, 0.f, 0.f, 1.f}, colB{0.f, 1.f, 0.f, 0.f};
    UniformBlock ubA(sh->getProgram(), "BlockA"), ubB(sh->getProgram(), "BlockB");
    ubA.addVarName("colA", &colA[0], GL_FLOAT_VEC4);
    ubB.addVarName("colB", &colB[0], GL_FLOAT_VEC4);
    ubA.update();
    ubB.update();
    ubA.bind();
    ubB.bind();
    EXPECT_EQ(render(sh, winSize()), kYellowPx);
}

TEST(UniformBlockNoGLTest, TypeSize) {
    const std::vector<std::pair<GLenum, size_t>> cases{
        {GL_FLOAT, 4},       {GL_FLOAT_VEC2, 8},  {GL_FLOAT_VEC3, 12},  {GL_FLOAT_VEC4, 16},
        {GL_INT, 4},         {GL_INT_VEC4, 16},   {GL_UNSIGNED_INT, 4}, {GL_UNSIGNED_INT_VEC3, 12},
        {GL_BOOL, 1},        {GL_FLOAT_MAT2, 16}, {GL_FLOAT_MAT3, 36},  {GL_FLOAT_MAT4, 64},
        {GL_FLOAT_MAT4x3, 48}, {GL_TEXTURE_2D, 0},
    };
    for (const auto& [type, size] : cases) {
        EXPECT_EQ(UniformBlock::TypeSize(type), size) << type;
    }
}

}  // namespace ara::GLBaseUnitTest::UniformBlockTest
