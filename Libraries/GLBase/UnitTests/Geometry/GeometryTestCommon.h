#pragma once

#include "GLBaseUnitTestCommon.h"

#include <GeoPrimitives/GeoPrimitive.h>
#include <Meshes/Mesh.h>
#include <Utils/VAO.h>

namespace ara::GLBaseUnitTest::Geometry {

inline constexpr glm::ivec2 kWinSize{64, 64};
inline constexpr Rgba       kWhitePx{255, 255, 255, 255};

/// downloads count elements of type T from a GL buffer
template <typename T = float>
std::vector<T> readBuffer(GLuint buf, size_t count, GLenum target = GL_ARRAY_BUFFER) {
    std::vector<T> out(count);
    glBindBuffer(target, buf);
    glGetBufferSubData(target, 0, static_cast<GLsizeiptr>(count * sizeof(T)), out.data());
    glBindBuffer(target, 0);
    return out;
}

/// size in bytes of a GL buffer
inline GLint bufferSize(GLuint buf, GLenum target = GL_ARRAY_BUFFER) {
    GLint size = 0;
    glBindBuffer(target, buf);
    glGetBufferParameteriv(target, GL_BUFFER_SIZE, &size);
    glBindBuffer(target, 0);
    return size;
}

/// downloads the VBO of the given attribute as vec<N>
template <int N>
std::vector<glm::vec<N, float>> readAttrib(VAO& vao, CoordType t, size_t nrVert) {
    return readBuffer<glm::vec<N, float>>(vao.getVBO(t), nrVert);
}

/// the element buffer content of the vao, assuming GLuint indices
inline std::vector<GLuint> readIndices(VAO& vao) {
    glBindVertexArray(0);
    return readBuffer<GLuint>(vao.getElementBuffer(), vao.getNrIndices(), GL_ELEMENT_ARRAY_BUFFER);
}

/// the positions of a Mesh as vec3
inline std::vector<glm::vec3> meshVec3(Mesh& m, CoordType t = CoordType::Position) {
    std::vector<glm::vec3> out;
    auto*                  v = t == CoordType::Position ? m.getPositions() : m.getNormals();
    for (size_t i = 0; i + 2 < v->size(); i += 3) {
        out.emplace_back((*v)[i], (*v)[i + 1], (*v)[i + 2]);
    }
    return out;
}

/// clears the window, binds the standard color shader with the given matrix and calls draw. Sets the default
/// color attribute (location 3) to red, which is used by primitives without a color buffer.
inline void renderWith(ShaderCollector& shCol, const std::function<void()>& draw, glm::mat4 pvm = glm::mat4(1.f)) {
    glClearColor(0.f, 0.f, 0.f, 1.f);
    beginFrame(kWinSize);
    glVertexAttrib4f(toType(CoordType::Color), 1.f, 0.f, 0.f, 1.f);
    auto sh = shCol.getStdCol();
    sh->begin();
    sh->setUniformMatrix4fv("m_pvm", &pvm[0][0]);
    draw();
    Shaders::end();
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

/// pixel at normalized device coordinates (-1|1) in the default kWinSize window
inline Rgba pixelAtNdc(float x, float y) {
    return readPixel(glm::ivec2((glm::vec2{x, y} * 0.5f + 0.5f) * glm::vec2(kWinSize)));
}

}  // namespace ara::GLBaseUnitTest::Geometry
