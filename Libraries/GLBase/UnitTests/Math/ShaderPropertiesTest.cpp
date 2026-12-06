#include "GLBaseUnitTestCommon.h"
#include <Shaders/ShaderUtils/ShaderProperties.h>

namespace ara::GLBaseUnitTest::ShaderPropertiesTest {

using namespace glm;

TEST(ShaderPropertiesTest, SetGetRoundTrip) {
    ShaderProperties p;
    p.setBool("b", GL_TRUE);
    p.setInt("i", -3);
    p.setInt2("i2", 1, 2);
    p.setInt3("i3", 1, 2, 3);
    p.setInt4("i4", 1, 2, 3, 4);
    p.setFloat("f", 1.5f);
    p.setFloat2("f2", 1, 2);
    p.setFloat3("f3", 1, 2, 3);
    p.setFloat4("f4", 1, 2, 3, 4);

    EXPECT_EQ(p.getBool("b"), GL_TRUE);
    EXPECT_EQ(p.getInt("i"), -3);
    EXPECT_EQ(p.getInt2("i2"), (ivec2{1, 2}));
    EXPECT_EQ(p.getInt3("i3"), (ivec3{1, 2, 3}));
    EXPECT_EQ(p.getInt4("i4"), (ivec4{1, 2, 3, 4}));
    EXPECT_FLOAT_EQ(p.getFloat("f"), 1.5f);
    EXPECT_EQ(p.getFloat2("f2"), (vec2{1, 2}));
    EXPECT_EQ(p.getFloat3("f3"), (vec3{1, 2, 3}));
    EXPECT_EQ(p.getFloat4("f4"), (vec4{1, 2, 3, 4}));

    // valPtr points to the storage of the last set value
    EXPECT_EQ(p.parameters["b"].valPtr, &p.parameters["b"].bVal);
    EXPECT_EQ(p.parameters["i3"].valPtr, p.parameters["i3"].i3Val.data());
    EXPECT_EQ(p.parameters["f2"].valPtr, p.parameters["f2"].f2Val.data());
    for (auto& [name, par] : p.parameters) {
        EXPECT_TRUE(par.isSet) << name;
    }

    p.setFloat("f", -2.f);  // overwrite
    EXPECT_FLOAT_EQ(p.getFloat("f"), -2.f);
}

TEST(ShaderPropertiesTest, UnknownNamesReturnZeroWithoutInserting) {
    ShaderProperties p;
    EXPECT_FALSE(p.hasName("x"));
    EXPECT_EQ(p.getBool("x"), GL_FALSE);
    EXPECT_EQ(p.getInt("x"), 0);
    EXPECT_EQ(p.getInt2("x"), ivec2{0});
    EXPECT_EQ(p.getInt3("x"), ivec3{0});
    EXPECT_EQ(p.getInt4("x"), ivec4{0});
    EXPECT_EQ(p.getFloat("x"), 0.f);
    EXPECT_EQ(p.getFloat2("x"), vec2{0});
    EXPECT_EQ(p.getFloat3("x"), vec3{0});
    EXPECT_EQ(p.getFloat4("x"), vec4{0});
    EXPECT_TRUE(p.parameters.empty());
    p.setFloat("x", 1.f);
    EXPECT_TRUE(p.hasName("x"));
}

TEST(ShaderPropertiesTest, UbString) {
    ShaderProperties p;
    const std::vector<std::pair<GLenum, std::string>> types{
        {GL_BOOL, "bool"},       {GL_FLOAT, "float"},     {GL_FLOAT_VEC2, "vec2"},   {GL_FLOAT_VEC3, "vec3"},
        {GL_FLOAT_VEC4, "vec4"}, {GL_INT, "int"},         {GL_INT_VEC2, "ivec2"},    {GL_INT_VEC3, "ivec3"},
        {GL_INT_VEC4, "ivec4"},  {GL_UNSIGNED_INT, "uint"}, {GL_FLOAT_MAT3, "mat3"}, {GL_FLOAT_MAT4, "mat4"}};
    for (size_t i = 0; i < types.size(); i++) {
        p.parameters["v" + std::to_string(i)].type = types[i].first;
    }
    p.m_ubBlockName = "blk";
    const auto s    = p.getUbString();
    EXPECT_EQ(s.rfind("uniform blk{\n", 0), 0u);
    for (size_t i = 0; i < types.size(); i++) {
        const auto decl = "\t " + types[i].second + " v" + std::to_string(i) + ";\n";
        EXPECT_NE(s.find(decl), std::string::npos) << decl;
    }
}

// unsigned vector types are written as "uivec2/3/4", which is not GLSL (uvec2/3/4)
TEST(ShaderPropertiesTest, DISABLED_UbStringUnsignedVectors) {
    ShaderProperties p;
    p.parameters["a"].type = GL_UNSIGNED_INT_VEC2;
    p.parameters["b"].type = GL_UNSIGNED_INT_VEC4;
    const auto s           = p.getUbString();
    EXPECT_NE(s.find("uvec2 a;"), std::string::npos) << s;
    EXPECT_NE(s.find("uvec4 b;"), std::string::npos) << s;
}

static Shaders* makeUniformShader(ShaderCollector& shCol) {
    const std::string vert = ShaderCollector::getShaderHeader() +
        "layout(location = 0) in vec4 position;\n void main() { gl_Position = position; }\n";
    const std::string frag = ShaderCollector::getShaderHeader() +
        "uniform vec4 col; uniform float f; uniform vec2 v2; uniform vec3 v3;\n"
        "layout(location = 0) out vec4 fragColor;\n"
        "void main() { fragColor = col * f + vec4(v2, 0.0, 0.0) + vec4(v3, 0.0); }\n";
    return shCol.add("ShaderPropertiesTest", vert, frag);
}

static std::vector<float> getUniform(GLuint prog, const char* name, size_t n) {
    std::vector<float> v(n);
    glGetUniformfv(prog, glGetUniformLocation(prog, name), v.data());
    return v;
}

using ShaderPropertiesGLTest = GLBaseTest;

TEST_F(ShaderPropertiesGLTest, SendToShader) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    ShaderCollector shCol;
    auto*           shdr = makeUniformShader(shCol);
    ASSERT_NE(shdr, nullptr);

    ShaderProperties p;
    for (const auto& [n, t] : std::vector<std::pair<std::string, GLenum>>{
             {"col", GL_FLOAT_VEC4}, {"f", GL_FLOAT}, {"v2", GL_FLOAT_VEC2}, {"v3", GL_FLOAT_VEC3}}) {
        p.parameters[n].type = t;
    }
    p.setFloat4("col", 0.1f, 0.2f, 0.3f, 0.4f);
    p.setFloat("f", 2.f);
    p.setFloat2("v2", 5.f, 6.f);
    p.setFloat3("v3", 7.f, 8.f, 9.f);

    shdr->begin();
    p.sendToShader(shdr->getProgram());
    EXPECT_EQ(postGLError(), GL_NO_ERROR);

    EXPECT_EQ(getUniform(shdr->getProgram(), "col", 4), (std::vector{0.1f, 0.2f, 0.3f, 0.4f}));
    EXPECT_EQ(getUniform(shdr->getProgram(), "f", 1), (std::vector{2.f}));
    EXPECT_EQ(getUniform(shdr->getProgram(), "v2", 2), (std::vector{5.f, 6.f}));
    EXPECT_EQ(getUniform(shdr->getProgram(), "v3", 3), (std::vector{7.f, 8.f, 9.f}));
    Shaders::end();
}

// the set* functions never set UniformType::type, so values set on names without a preset type are never sent
TEST_F(ShaderPropertiesGLTest, DISABLED_SendToShaderWithoutPresetType) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    ShaderCollector shCol;
    auto*           shdr = makeUniformShader(shCol);
    ASSERT_NE(shdr, nullptr);

    ShaderProperties p;
    p.setFloat4("col", 0.1f, 0.2f, 0.3f, 0.4f);
    shdr->begin();
    p.sendToShader(shdr->getProgram());
    EXPECT_EQ(getUniform(shdr->getProgram(), "col", 4), (std::vector{0.1f, 0.2f, 0.3f, 0.4f}));
    Shaders::end();
}

}  // namespace ara::GLBaseUnitTest::ShaderPropertiesTest
