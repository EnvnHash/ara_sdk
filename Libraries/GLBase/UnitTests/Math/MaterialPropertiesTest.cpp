#include "GLBaseUnitTestCommon.h"
#include <Shaders/ShaderUtils/MaterialProperties.h>

namespace ara::GLBaseUnitTest::MaterialPropertiesTest {

using namespace glm;

TEST(MaterialPropertiesTest, Defaults) {
    MaterialProperties m;
    EXPECT_EQ(m.getAmbient(), (vec4{0.1f, 0.1f, 0.1f, 1.f}));
    EXPECT_EQ(m.getDiffuse(), vec4{1.f});
    EXPECT_EQ(m.getEmissive(), vec4{0.f});
    EXPECT_EQ(m.getSpecular(), vec4{0.f});
    EXPECT_FLOAT_EQ(m.getShininess(), 70.f);
    EXPECT_FLOAT_EQ(m.getStrength(), 0.5f);

    EXPECT_EQ(m.parameters.size(), 6u);
    for (const auto* n : {"ambient", "diffuse", "emissive", "specular"}) {
        EXPECT_EQ(m.parameters[n].type, static_cast<GLenum>(GL_FLOAT_VEC4)) << n;
        EXPECT_TRUE(m.parameters[n].isSet) << n;
        EXPECT_EQ(m.parameters[n].valPtr, m.parameters[n].f4Val.data()) << n;
    }
    for (const auto* n : {"shininess", "strength"}) {
        EXPECT_EQ(m.parameters[n].type, static_cast<GLenum>(GL_FLOAT)) << n;
    }
}

TEST(MaterialPropertiesTest, SettersRoundTrip) {
    MaterialProperties m;
    m.setAmbient(0.1f, 0.2f, 0.3f, 0.4f);
    m.setDiffuse(0.5f, 0.6f, 0.7f, 0.8f);
    m.setEmissive(0.9f, 1.f, 0.f, 0.1f);
    m.setSpecular(0.2f, 0.3f, 0.4f, 0.5f);
    m.setShininess(12.f);
    m.setStrength(0.25f);

    EXPECT_EQ(m.getAmbient(), (vec4{0.1f, 0.2f, 0.3f, 0.4f}));
    EXPECT_EQ(m.getDiffuse(), (vec4{0.5f, 0.6f, 0.7f, 0.8f}));
    EXPECT_EQ(m.getEmissive(), (vec4{0.9f, 1.f, 0.f, 0.1f}));
    EXPECT_EQ(m.getSpecular(), (vec4{0.2f, 0.3f, 0.4f, 0.5f}));
    EXPECT_EQ(m.getFloat4("diffuse"), m.getDiffuse());
    EXPECT_FLOAT_EQ(m.getShininess(), 12.f);
    EXPECT_FLOAT_EQ(m.getStrength(), 0.25f);

    m.setupStd();
    EXPECT_EQ(m.getDiffuse(), vec4{1.f});
    EXPECT_FLOAT_EQ(m.getShininess(), 70.f);
}

TEST(MaterialPropertiesTest, UniformBlockString) {
    MaterialProperties m;
    const auto         s = m.getUbString();
    EXPECT_EQ(s.rfind("uniform shdrPar{\n", 0), 0u);
    for (const auto* decl : {"vec4 ambient;", "vec4 diffuse;", "vec4 emissive;", "vec4 specular;", "float shininess;",
                             "float strength;"}) {
        EXPECT_NE(s.find(decl), std::string::npos) << decl;
    }
    EXPECT_EQ(s.substr(s.size() - 3), "};\n");
}

}  // namespace ara::GLBaseUnitTest::MaterialPropertiesTest
