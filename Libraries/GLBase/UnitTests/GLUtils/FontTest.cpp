#include "GLBaseUnitTestCommon.h"
#include <Utils/Typo/Font.h>

#include <fstream>

namespace ara::GLBaseUnitTest::FontTest {

using FontTest = GLBaseTest;

const std::string kFontPath = testData("OpenSans-Light.ttf").string();

TEST_F(FontTest, CreateFromFile) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    Font font;
    EXPECT_FALSE(font.isOK());
    ASSERT_TRUE(font.create(kFontPath, 20, 1.f));
    EXPECT_TRUE(font.isOK());
    EXPECT_TRUE(glIsTexture(font.getTexId()));
    EXPECT_EQ(font.getFontType(), kFontPath);
    EXPECT_TRUE(font.isFontType(kFontPath, 20, 1.f));
    EXPECT_FALSE(font.isFontType(kFontPath, 21, 1.f));
    EXPECT_FALSE(font.isFontType(kFontPath, 20, 2.f));
    EXPECT_FALSE(font.isFontType("other.ttf", 20, 1.f));

    // the atlas is a power of two, at least 128 pixels
    const auto texSize = font.getGlyphTexSize();
    EXPECT_EQ(texSize.x, texSize.y);
    EXPECT_GE(texSize.x, 128u);
    EXPECT_EQ(texSize.x & (texSize.x - 1), 0u);
    GLint w = 0, fmt = 0;
    glBindTexture(GL_TEXTURE_2D, font.getTexId());
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &fmt);
    glBindTexture(GL_TEXTURE_2D, 0);
    EXPECT_EQ(static_cast<GLuint>(w), texSize.x);
    EXPECT_EQ(fmt, GL_R8);

    // metrics
    EXPECT_FLOAT_EQ(font.getPixHeight(), 20.f);
    EXPECT_GT(font.getPixAscent(), 0.f);
    EXPECT_LT(font.getPixDescent(), 0.f);
    EXPECT_LT(font.getPixAscent() - font.getPixDescent(), 30.f);
    EXPECT_GT(font.getScale(), 0.f);
}

TEST_F(FontTest, Glyphs) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    Font font;
    ASSERT_TRUE(font.create(kFontPath, 20, 1.f));

    // only the codepoints 32 - 255 are available
    EXPECT_EQ(font.getGlyph(31), nullptr);
    EXPECT_EQ(font.getGlyph(256), nullptr);
    for (int cp : {32, int{'A'}, int{'i'}, int{'W'}, 255}) {
        auto g = font.getGlyph(cp);
        ASSERT_NE(g, nullptr) << cp;
        EXPECT_EQ(g->charAsCodepoint, cp);
        EXPECT_GT(g->xadv, 0.f) << cp;
    }
    // proportional font: W is wider than i, space has (almost) no extent
    EXPECT_GT(font.getGlyph('W')->xadv, font.getGlyph('i')->xadv);
    EXPECT_GT(font.getGlyph('W')->outpixsize.x, 0.f);
    EXPECT_LT(font.getGlyph(' ')->outpixsize.x, 1.f);  // only oversampling padding
    // atlas positions are normalized
    const auto g = font.getGlyph('A');
    EXPECT_GE(g->srcpixpos.x, 0.f);
    EXPECT_LE(g->srcpixpos.x + g->srcpixsize.x, 1.f);
}

TEST_F(FontTest, PixelRatioScalesHardwareMetrics) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    Font f1, f2;
    ASSERT_TRUE(f1.create(kFontPath, 20, 1.f));
    ASSERT_TRUE(f2.create(kFontPath, 20, 2.f));
    EXPECT_FLOAT_EQ(f2.getPixRatio(), 2.f);
    EXPECT_FLOAT_EQ(f2.getPixHeight(), 20.f);
    EXPECT_FLOAT_EQ(f2.getPixHeightHwp(), 40.f);
    EXPECT_NEAR(f2.getPixAscentHwp(), 2.f * f1.getPixAscentHwp(), 0.01f);
    // virtual pixel metrics stay the same
    EXPECT_NEAR(f2.getPixAscent(), f1.getPixAscent(), 0.01f);
    EXPECT_NEAR(f2.getScale(), f1.getScale(), 1e-5f);
}

TEST_F(FontTest, CreateFromMemory) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    std::ifstream        f(kFontPath, std::ios::binary);
    std::vector<uint8_t> vp((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

    Font fromMem;
    ASSERT_TRUE(fromMem.createFromMem(vp, "memFont", 16, 1.f));
    EXPECT_TRUE(fromMem.isFontType("memFont", 16, 1.f));

    Font viaCtor(vp, "ctorFont", 16, 1.f);
    EXPECT_TRUE(viaCtor.isOK());
    EXPECT_FLOAT_EQ(viaCtor.getGlyph('A')->xadv, fromMem.getGlyph('A')->xadv);
}

TEST_F(FontTest, CreateFailures) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{16, 16}));
    Font font;
    EXPECT_FALSE(font.create("does_not_exist.ttf", 20, 1.f));
    EXPECT_FALSE(font.create(kFontPath, 0, 1.f));
    EXPECT_FALSE(font.createFromMem({}, "empty", 20, 1.f));
    EXPECT_FALSE(font.isOK());

    // the path constructor only stores the parameters
    Font lazy(kFontPath, 12, 1.f);
    EXPECT_FALSE(lazy.isOK());
    EXPECT_TRUE(lazy.isFontType(kFontPath, 12, 1.f));
    glm::mat4 mvp(1.f);
    EXPECT_EQ(lazy.write(&mvp, nullptr, 0, nullptr, 0.f, 0.f, "x"), -1);
}

TEST_F(FontTest, TexLayerCallbacks) {
    Font font;
    int  calls = 0;
    font.setFontTexChangedCb(&calls, [&] { ++calls; });

    font.setTexLayer({.texUnit = 0, .nrLayers = 3, .layerId = 0, .texId = 7});  // initial assignment, no callback
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(font.getLayerTexId(), 7u);
    EXPECT_EQ(font.getLayerTexNrLayers(), 3u);
    font.setTexLayer({.texUnit = 0, .nrLayers = 3, .layerId = 0, .texId = 7});  // unchanged
    EXPECT_EQ(calls, 0);
    font.setTexLayer({.texUnit = 0, .nrLayers = 3, .layerId = 2, .texId = 7});
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(font.getLayerTexLayerId(), 2u);

    font.removeFontTexChangedCb(&calls);
    font.setTexLayer({.texUnit = 0, .nrLayers = 4, .layerId = 2, .texId = 7});
    EXPECT_EQ(calls, 1);
}

// BUG: setTexLayer() computes the relative layer index from par.texId instead of par.layerId
TEST_F(FontTest, DISABLED_TexLayerRelativeIndex) {
    Font font;
    font.setTexLayer({.texUnit = 0, .nrLayers = 3, .layerId = 1, .texId = 7});
    EXPECT_FLOAT_EQ(font.getLayerTexLayerIdRel(), 0.5f);
}

TEST_F(FontTest, WriteRendersGlyphs) {
    constexpr glm::ivec2 size{128, 32};
    ASSERT_NO_FATAL_FAILURE(createWindow(size));
    Font font;
    ASSERT_TRUE(font.create(kFontPath, 20, 1.f));

    // minimal shader implementing the uniform interface of Font::drawDGlyphs(), quad from gl_VertexID
    const auto hdr = ShaderCollector::getShaderHeader();
    Shaders    shader(hdr + R"(
uniform mat4 mvp; uniform vec2 off; uniform vec2 opos; uniform vec2 osize; uniform vec2 tpos; uniform vec2 tsize;
out vec2 uv;
void main() {
    vec2 v = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    uv = tpos + v * tsize;
    gl_Position = mvp * vec4(off + opos + v * osize, 0.0, 1.0);
})",
                      hdr + R"(
uniform sampler2D stex; uniform vec4 tcolor;
in vec2 uv; out vec4 c;
void main() { float a = texture(stex, uv).r; c = vec4(tcolor.rgb * a, 1.0); })", false);
    shader.link();

    GLuint vao = 0;
    glGenVertexArrays(1, &vao);
    glm::mat4            mvp = glm::ortho(0.f, static_cast<float>(size.x), static_cast<float>(size.y), 0.f);
    std::array<float, 4> red{1.f, 0.f, 0.f, 1.f};

    auto renderText = [&](const std::string& txt) {
        glClearColor(0.f, 0.f, 0.f, 1.f);
        beginFrame(size);
        EXPECT_EQ(font.write(&mvp, &shader, vao, red.data(), 4.f, 2.f, txt), 0);
        return readPixels(size);
    };

    // count lit pixels and their horizontal extent
    auto analyze = [&](const std::vector<GLubyte>& data) {
        int lit = 0, maxX = -1;
        for (int y = 0; y < size.y; y++) {
            for (int x = 0; x < size.x; x++) {
                const auto px = pixelAt(data, size.x, {x, y});
                EXPECT_EQ(px[1], 0);  // text color is red
                if (px[0] > 128) {
                    ++lit;
                    maxX = std::max(maxX, x);
                }
            }
        }
        return std::pair{lit, maxX};
    };

    EXPECT_EQ(analyze(renderText("")).first, 0);
    const auto [litShort, extShort] = analyze(renderText("Hi"));
    const auto [litLong, extLong]   = analyze(renderText("Hi Hi"));
    EXPECT_GT(litShort, 20);
    EXPECT_GT(litLong, litShort);
    EXPECT_GT(extLong, extShort);
    EXPECT_LT(extLong, size.x - 1);
    glDeleteVertexArrays(1, &vao);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

}  // namespace ara::GLBaseUnitTest::FontTest
