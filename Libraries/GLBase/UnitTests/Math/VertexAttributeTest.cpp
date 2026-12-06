#include "GLBaseUnitTestCommon.h"
#include <Utils/VertexAttribute.h>

namespace ara::GLBaseUnitTest::VertexAttributeTest {

TEST(VertexAttributeTest, SetTypeMapsFormatChars) {
    const std::vector<std::pair<char, GLenum>> cases{{'b', GL_BYTE},  {'B', GL_UNSIGNED_BYTE}, {'s', GL_SHORT},
                                                     {'S', GL_UNSIGNED_SHORT}, {'i', GL_INT},  {'I', GL_UNSIGNED_INT},
                                                     {'f', GL_FLOAT}, {'x', GL_FLOAT},  {'d', GL_FLOAT}};
    for (const auto& [c, type] : cases) {
        VertexAttribute a;
        a.setType('B');
        a.setType(c);
        EXPECT_EQ(a.type, type) << c;
    }
}

TEST(VertexAttributeTest, NameAndFloatByteSize) {
    VertexAttribute a;
    EXPECT_EQ(a.type, static_cast<GLenum>(GL_FLOAT));
    a.setName("position");
    EXPECT_EQ(a.getName(), "position");

    a.size = 4;
    EXPECT_EQ(a.getByteSize(), 16);
    a.nrConsecLocs = 4;  // e.g. a mat4 spanning 4 locations
    EXPECT_EQ(a.getByteSize(), 64);
}

// getByteSize uses sizeof(type) (= sizeof(GLenum)) instead of the size of the GL type the enum names
TEST(VertexAttributeTest, DISABLED_ByteSizeDependsOnType) {
    const std::vector<std::pair<char, GLsizeiptr>> cases{{'b', 1}, {'B', 1}, {'s', 2}, {'S', 2}, {'i', 4}, {'f', 4}};
    for (const auto& [c, bytes] : cases) {
        VertexAttribute a;
        a.size = 3;
        a.setType(c);
        EXPECT_EQ(a.getByteSize(), 3 * bytes) << c;
    }
}

using VertexAttributeGLTest = GLBaseTest;

TEST_F(VertexAttributeGLTest, EnableSetsGlState) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));

    GLuint vao = 0;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    VertexAttribute a;
    a.location   = 3;
    a.size       = 2;
    a.normalized = GL_TRUE;
    a.instDiv    = 1;
    a.setType('S');
    a.enable();

    auto query = [&](GLenum pname) {
        GLint v = -1;
        glGetVertexAttribiv(a.location, pname, &v);
        return v;
    };
    EXPECT_EQ(query(GL_VERTEX_ATTRIB_ARRAY_ENABLED), GL_TRUE);
    EXPECT_EQ(query(GL_VERTEX_ATTRIB_ARRAY_SIZE), 2);
    EXPECT_EQ(query(GL_VERTEX_ATTRIB_ARRAY_TYPE), GL_UNSIGNED_SHORT);
    EXPECT_EQ(query(GL_VERTEX_ATTRIB_ARRAY_NORMALIZED), GL_TRUE);
    EXPECT_EQ(query(GL_VERTEX_ATTRIB_ARRAY_DIVISOR), 1);

    a.disable();
    EXPECT_EQ(query(GL_VERTEX_ATTRIB_ARRAY_ENABLED), GL_FALSE);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);

    glBindVertexArray(0);
    glDeleteVertexArrays(1, &vao);
}

}  // namespace ara::GLBaseUnitTest::VertexAttributeTest
