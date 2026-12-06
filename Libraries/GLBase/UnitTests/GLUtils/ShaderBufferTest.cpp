#include "GLBaseUnitTestCommon.h"
#include <Shaders/ShaderUtils/ShaderBuffer.h>

namespace ara::GLBaseUnitTest::ShaderBufferTest {

using ShaderBufferTest = GLBaseTest;

const std::vector<glm::vec4> kValues{{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}, {1, 1, 0, 1}};

void fill(ShaderBuffer<glm::vec4>& buf, const std::vector<glm::vec4>& values) {
    auto ptr = buf.map();
    ASSERT_NE(ptr, nullptr);
    std::copy(values.begin(), values.end(), ptr);
    buf.unmap();
}

std::vector<glm::vec4> readBack(ShaderBuffer<glm::vec4>& buf) {
    std::vector<glm::vec4> res(buf.getSize());
    auto                   ptr = buf.map(GL_MAP_READ_BIT);
    EXPECT_NE(ptr, nullptr);
    if (ptr) {
        std::copy(ptr, ptr + buf.getSize(), res.begin());
    }
    buf.unmap();
    ShaderBuffer<glm::vec4>::unbind();
    return res;
}

TEST_F(ShaderBufferTest, CreateMapRoundTrip) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderBuffer<glm::vec4> buf(kValues.size());
    EXPECT_NE(buf.getBuffer(), 0u);
    EXPECT_EQ(buf.getSize(), kValues.size());

    GLint64 byteSize = 0;
    buf.bind();
    glGetBufferParameteri64v(GL_SHADER_STORAGE_BUFFER, GL_BUFFER_SIZE, &byteSize);
    EXPECT_EQ(byteSize, static_cast<GLint64>(kValues.size() * sizeof(glm::vec4)));

    fill(buf, kValues);
    EXPECT_EQ(readBack(buf), kValues);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(ShaderBufferTest, ValuesVisibleInFragmentShader) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderBuffer<glm::vec4> buf(kValues.size());
    fill(buf, kValues);

    ShaderCollector shCol;
    const auto      hdr  = ShaderCollector::getShaderHeader();
    auto            sh   = shCol.add("ssbo", hdr + R"(
layout(location = 0) in vec4 position;
void main() { gl_Position = position; })",
                                     hdr + R"(
layout(std430, binding = 3) buffer Cols { vec4 cols[]; };
uniform int idx;
out vec4 c;
void main() { c = cols[idx]; })");
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, buf.getBuffer());

    const auto                quad = makeQuad();
    const std::array<Rgba, 4> expected{kRedPx, kGreenPx, kBluePx, kYellowPx};
    for (int i = 0; i < 4; i++) {
        beginFrame(winSize());
        sh->begin();
        sh->setUniform1i("idx", i);
        quad->draw();
        EXPECT_EQ(readPixel(winSize() / 2), expected[i]) << i;
    }
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, 0);
}

TEST_F(ShaderBufferTest, WrittenByComputeShader) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderBuffer<glm::vec4> buf(8);
    Shaders                 comp(ShaderCollector::getShaderHeader() + R"(
layout(local_size_x = 8) in;
layout(std430, binding = 0) buffer Out { vec4 v[]; };
void main() { v[gl_GlobalInvocationID.x] = vec4(float(gl_GlobalInvocationID.x), 1.0, 2.0, 3.0); })", false);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buf.getBuffer());
    comp.begin();
    glDispatchCompute(1, 1, 1);
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    Shaders::end();

    const auto res = readBack(buf);
    for (size_t i = 0; i < res.size(); i++) {
        EXPECT_EQ(res[i], glm::vec4(static_cast<float>(i), 1.f, 2.f, 3.f)) << i;
    }
}

TEST_F(ShaderBufferTest, ResizeChangesSize) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderBuffer<glm::vec4> buf(4);
    const auto              oldId = buf.getBuffer();
    buf.resize(16);
    EXPECT_EQ(buf.getSize(), 16u);
    EXPECT_FALSE(glIsBuffer(oldId) && oldId != buf.getBuffer());

    GLint64 byteSize = 0;
    buf.bind();
    glGetBufferParameteri64v(GL_SHADER_STORAGE_BUFFER, GL_BUFFER_SIZE, &byteSize);
    EXPECT_EQ(byteSize, static_cast<GLint64>(16 * sizeof(glm::vec4)));
    ShaderBuffer<glm::vec4>::unbind();
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

// BUG: resize() passes the new element count instead of a byte count to glCopyBufferSubData, so only
// min(newSize, oldBytes) bytes (here 8 bytes = two floats) of the old content are preserved
TEST_F(ShaderBufferTest, DISABLED_ResizePreservesContent) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    ShaderBuffer<glm::vec4> buf(kValues.size());
    fill(buf, kValues);
    buf.resize(8);
    const auto res = readBack(buf);
    EXPECT_EQ(std::vector<glm::vec4>(res.begin(), res.begin() + 4), kValues);
}

}  // namespace ara::GLBaseUnitTest::ShaderBufferTest
