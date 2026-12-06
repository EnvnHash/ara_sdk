#include "GLBaseUnitTestCommon.h"
#include <Utils/FBO.h>

#include <fstream>
#include <set>

namespace ara::GLBaseUnitTest::FBOTest {

using FBOTest = GLBaseTest;

constexpr glm::ivec2 kSize{8, 4};

/// downloads attachment attNr of the FBO as tightly packed RGBA8
std::vector<GLubyte> downloadAtt(FBO& fbo, int attNr = 0) {
    std::vector<GLubyte> data(static_cast<size_t>(fbo.getWidth()) * fbo.getHeight() * 4);
    glBindTexture(GL_TEXTURE_2D, fbo.getColorImg(attNr));
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
    return data;
}

/// expects all pixels of an RGBA8 download to have the given value
void expectUniform(const std::vector<GLubyte>& data, const Rgba& expected, int eps = 0) {
    ASSERT_FALSE(data.empty());
    for (size_t i = 0; i < data.size(); i += 4) {
        for (int c = 0; c < 4; c++) {
            ASSERT_NEAR(data[i + c], expected[c], eps) << "pixel " << i / 4 << " channel " << c;
        }
    }
}

void bindClear(FBO& fbo, const glm::vec4& c) {
    fbo.bind();
    fbo.clearToColor(c.r, c.g, c.b, c.a);
    fbo.unbind();
}

TEST_F(FBOTest, InitParamsAreApplied) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    fbo(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y, .depthBuf = true});

    EXPECT_TRUE(fbo.isInited());
    EXPECT_EQ(fbo.getWidth(), static_cast<GLuint>(kSize.x));
    EXPECT_EQ(fbo.getHeight(), static_cast<GLuint>(kSize.y));
    EXPECT_EQ(fbo.getType(), static_cast<GLenum>(GL_RGBA8));
    EXPECT_EQ(fbo.getTarget(), static_cast<GLenum>(GL_TEXTURE_2D));
    EXPECT_EQ(fbo.getNrAttachments(), 1);
    EXPECT_EQ(fbo.getNrChan(), 4u);
    EXPECT_FALSE(fbo.isMultiSample());
    EXPECT_TRUE(fbo.getHasDepthBuffer());
    EXPECT_NE(fbo.getDepthImg(), 0u);
    EXPECT_NE(fbo.getColorImg(), 0u);
    EXPECT_EQ(fbo.getColorImg(1), 0u);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo.getFbo());
    EXPECT_EQ(glCheckFramebufferStatus(GL_FRAMEBUFFER), static_cast<GLenum>(GL_FRAMEBUFFER_COMPLETE));
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
}

TEST_F(FBOTest, ClearFunctions) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    fbo(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});

    const std::vector<std::pair<std::function<void()>, Rgba>> cases{
        {[&] { fbo.clearToColor(0.f, 1.f, 0.f, 1.f); }, kGreenPx},
        {[&] { fbo.clear(); }, Rgba{0, 0, 0, 0}},
        {[&] { fbo.clearWhite(); }, Rgba{255, 255, 255, 0}},
        {[&] { fbo.clearAlpha(0.25f, 0.5f); }, Rgba{128, 128, 128, 191}},
    };
    for (const auto& [clearFunc, expected] : cases) {
        fbo.bind();
        clearFunc();
        fbo.unbind();
        expectUniform(downloadAtt(fbo), expected, 1);
    }
}

TEST_F(FBOTest, DownloadAsFloat) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    fbo(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y, .type = GL_RGBA32F});
    const glm::vec4 col{0.125f, -2.5f, 1000.f, 0.75f};
    bindClear(fbo, col);

    std::vector<glm::vec4> data(kSize.x * kSize.y);
    fbo.download(data.data(), GL_RGBA32F);
    EXPECT_EQ(postGLError(), GL_NO_ERROR);
    for (const auto& v : data) {
        ASSERT_EQ(v, col);
    }
}

TEST_F(FBOTest, BindSetsViewportAndUnbindRestores) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    fbo(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});

    const std::array<GLint, 4> outerVp{1, 2, 30, 40};
    glViewport(outerVp[0], outerVp[1], outerVp[2], outerVp[3]);
    std::array<GLint, 4> vp{};
    GLint                boundFbo = -1;

    fbo.bind();
    glGetIntegerv(GL_VIEWPORT, vp.data());
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &boundFbo);
    EXPECT_EQ(vp, (std::array<GLint, 4>{0, 0, kSize.x, kSize.y}));
    EXPECT_EQ(boundFbo, static_cast<GLint>(fbo.getFbo()));

    fbo.unbind();
    glGetIntegerv(GL_VIEWPORT, vp.data());
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &boundFbo);
    EXPECT_EQ(vp, outerVp);
    EXPECT_EQ(boundFbo, 0);
}

TEST_F(FBOTest, NestedBindRestoresOuterFbo) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    outer(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});
    FBO    inner(FboInitParams{.glbase = &glbase, .width = 2, .height = 2});

    outer.bind();
    inner.bind();
    inner.clearToColor(0.f, 0.f, 1.f, 1.f);
    inner.unbind();
    GLint boundFbo = -1;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &boundFbo);
    EXPECT_EQ(boundFbo, static_cast<GLint>(outer.getFbo()));
    outer.clearToColor(1.f, 0.f, 0.f, 1.f);
    outer.unbind();

    expectUniform(downloadAtt(inner), kBluePx);
    expectUniform(downloadAtt(outer), kRedPx);
}

TEST_F(FBOTest, DrawIntoFboAndSampleTexture) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    fbo(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});
    auto&  shCol = glbase.shaderCollector();

    // draw a green quad covering the left half of the FBO
    const auto quad = std::make_unique<Quad>(QuadInitParams{.pos = {-1.f, -1.f}, .size = {1.f, 2.f}, .color = {0.f, 1.f, 0.f, 1.f}});
    fbo.bind();
    fbo.clearToColor(0.f, 0.f, 1.f, 1.f);
    drawQuad(*quad, shCol.getStdCol());
    fbo.unbind();

    const auto data = downloadAtt(fbo);
    EXPECT_EQ(pixelAt(data, kSize.x, {1, 1}), kGreenPx);
    EXPECT_EQ(pixelAt(data, kSize.x, {kSize.x - 2, 1}), kBluePx);

    // the attachment is usable as texture
    fbo.setMinFilter(GL_NEAREST);
    fbo.setMagFilter(GL_NEAREST);
    const auto fullQuad = makeQuad();
    beginFrame(winSize());
    drawTexQuad(*fullQuad, shCol.getStdTex(), fbo.getColorImg());
    EXPECT_EQ(readPixel({4, 32}), kGreenPx);
    EXPECT_EQ(readPixel({60, 32}), kBluePx);
}

TEST_F(FBOTest, Resize) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    fbo(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y, .depthBuf = true});

    constexpr glm::ivec2 newSize{16, 12};
    fbo.resize(static_cast<uint>(newSize.x), static_cast<uint>(newSize.y));
    EXPECT_EQ(fbo.getWidth(), static_cast<GLuint>(newSize.x));
    EXPECT_EQ(fbo.getHeight(), static_cast<GLuint>(newSize.y));

    glm::ivec2 texSize{};
    glBindTexture(GL_TEXTURE_2D, fbo.getColorImg());
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &texSize.x);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &texSize.y);
    glBindTexture(GL_TEXTURE_2D, 0);
    EXPECT_EQ(texSize, newSize);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo.getFbo());
    EXPECT_EQ(glCheckFramebufferStatus(GL_FRAMEBUFFER), static_cast<GLenum>(GL_FRAMEBUFFER_COMPLETE));
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    bindClear(fbo, {1.f, 0.f, 1.f, 1.f});
    const auto data = downloadAtt(fbo);
    ASSERT_EQ(data.size(), static_cast<size_t>(newSize.x * newSize.y * 4));
    expectUniform(data, kMagentaPx);

    // zero width is ignored
    fbo.resize(0u, 5u);
    EXPECT_EQ(fbo.getWidth(), static_cast<GLuint>(newSize.x));
}

TEST_F(FBOTest, MultipleAttachments) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    fbo(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y, .nrAttachments = 3});
    ASSERT_EQ(fbo.getNrAttachments(), 3);

    const std::array<Rgba, 3> colors{kRedPx, kGreenPx, kBluePx};
    std::set<GLuint>          ids;
    fbo.bind();
    for (int i = 0; i < 3; i++) {
        ids.insert(fbo.getColorImg(i));
        fbo.clearToColor(colors[i][0] / 255.f, colors[i][1] / 255.f, colors[i][2] / 255.f, 1.f, i);
    }
    fbo.unbind();
    EXPECT_EQ(ids.size(), 3u);
    EXPECT_FALSE(ids.contains(0));
    EXPECT_EQ(fbo.getColorImg(3), 0u);

    for (int i = 0; i < 3; i++) {
        SCOPED_TRACE(i);
        expectUniform(downloadAtt(fbo, i), colors[i]);
    }

    // clearToColor without index clears all attachments
    fbo.bind();
    fbo.clearToColor(1.f, 1.f, 0.f, 1.f);
    fbo.unbind();
    for (int i = 0; i < 3; i++) {
        SCOPED_TRACE(i);
        expectUniform(downloadAtt(fbo, i), kYellowPx);
    }
}

TEST_F(FBOTest, BlitTo) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    src(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});
    FBO    dst(FboInitParams{.glbase = &glbase, .width = kSize.x * 2, .height = kSize.y * 2});
    bindClear(src, {0.f, 1.f, 1.f, 1.f});
    bindClear(dst, {0.f, 0.f, 0.f, 1.f});

    src.blitTo(&dst);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    expectUniform(downloadAtt(dst), kCyanPx);
}

TEST_F(FBOTest, MultisampleBlitToSingleSample) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    ms(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y,
                            .target = GL_TEXTURE_2D_MULTISAMPLE, .nrSamples = 4});
    FBO    ss(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});
    EXPECT_TRUE(ms.isMultiSample());
    EXPECT_EQ(ms.getNrSamples(), 4);

    bindClear(ms, {1.f, 1.f, 0.f, 1.f});
    ms.blitTo(&ss);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    expectUniform(downloadAtt(ss), kYellowPx);
}

TEST_F(FBOTest, FromTexRendersIntoExternalTexture) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase  glbase;
    Texture tex(&glbase);
    tex.allocate2D(kSize.x, kSize.y, GL_RGBA8, GL_RGBA, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);

    FBO fbo;
    fbo.setGlbase(&glbase);
    fbo.fromTexMan(&tex);
    EXPECT_EQ(fbo.getColorImg(), tex.getId());
    EXPECT_EQ(fbo.getWidth(), static_cast<GLuint>(kSize.x));
    bindClear(fbo, {1.f, 0.f, 0.f, 1.f});
    fbo.remove();  // must not delete the external texture

    EXPECT_TRUE(glIsTexture(tex.getId()));
    std::vector<GLubyte> data(kSize.x * kSize.y * 4);
    glBindTexture(GL_TEXTURE_2D, tex.getId());
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    expectUniform(data, kRedPx);
}

TEST_F(FBOTest, SharedFboSeesSameTextures) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    orig(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y, .nrAttachments = 2});

    FBO shared;
    shared.setGlbase(&glbase);
    shared.fromShared(&orig);
    EXPECT_NE(shared.getFbo(), orig.getFbo());
    EXPECT_EQ(shared.getColorImg(0), orig.getColorImg(0));
    EXPECT_EQ(shared.getColorImg(1), orig.getColorImg(1));
    EXPECT_EQ(shared.getWidth(), orig.getWidth());

    // drawing through the shared FBO writes into the original's textures
    bindClear(shared, {0.f, 1.f, 0.f, 1.f});
    expectUniform(downloadAtt(orig, 0), kGreenPx);
    expectUniform(downloadAtt(orig, 1), kGreenPx);

    // removing the shared FBO keeps the original's textures alive
    shared.remove();
    EXPECT_TRUE(glIsTexture(orig.getColorImg(0)));
    EXPECT_TRUE(glIsTexture(orig.getColorImg(1)));
}

// BUG: fromSharedSelectAttachment attaches the texture to GL_COLOR_ATTACHMENT0 but keeps the original draw buffer
// (e.g. GL_COLOR_ATTACHMENT1), so clearToColor()/drawing writes to an empty attachment
TEST_F(FBOTest, DISABLED_FromSharedSelectAttachmentDrawsIntoSelected) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    GLBase glbase;
    FBO    orig(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y, .nrAttachments = 2});

    FBO selected;
    selected.setGlbase(&glbase);
    selected.fromSharedSelectAttachment(&orig, 1);
    EXPECT_EQ(selected.getNrAttachments(), 1);
    EXPECT_EQ(selected.getColorImg(), orig.getColorImg(1));

    bindClear(orig, {0.f, 0.f, 0.f, 1.f});
    bindClear(selected, {1.f, 0.f, 1.f, 1.f});
    expectUniform(downloadAtt(orig, 0), kBlackPx);
    expectUniform(downloadAtt(orig, 1), kMagentaPx);
}

TEST_F(FBOTest, SaveToFileAsyncWithCopy) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{64, 64}));
    const std::filesystem::path file = "FBOTestAsync.png", copy = "FBOTestAsyncCopy.png";
    std::filesystem::remove(file);
    std::filesystem::remove(copy);
    {
        GLBase glbase;
        FBO    fbo(FboInitParams{.glbase = &glbase, .width = kSize.x, .height = kSize.y});
        bindClear(fbo, {0.f, 0.f, 1.f, 1.f});

        std::atomic<int> cbResult{-1};
        auto fut = fbo.saveToFileAsync(file, 0, GL_RGBA8, copy, [&](bool ok) { cbResult = ok; });
        EXPECT_TRUE(fut.get());
        EXPECT_EQ(cbResult, 1);

        // invalid attachment fails
        EXPECT_FALSE(fbo.saveToFileAsync("FBOTestInvalid.png", 1, GL_RGBA8).get());
    }

    // the file may be stored with or without alpha, so compare the color channels only
    const auto bitmap = loadBitmap(file);
    ASSERT_TRUE(bitmap);
    ASSERT_EQ(FreeImage::GetSizeFromBitmap(bitmap.get()), (std::array<uint32_t, 2>{kSize.x, kSize.y}));
    for (int y = 0; y < kSize.y; y++) {
        for (int x = 0; x < kSize.x; x++) {
            RGBQUAD c{};
            ASSERT_TRUE(FreeImage_GetPixelColor(bitmap.get(), x, y, &c));
            ASSERT_EQ((Rgba{c.rgbRed, c.rgbGreen, c.rgbBlue, 255}), kBluePx) << x << ", " << y;
        }
    }
    // the copy is byte identical
    auto readAll = [](const std::filesystem::path& p) {
        std::ifstream f(p, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), {});
    };
    EXPECT_EQ(readAll(file), readAll(copy));
    EXPECT_FALSE(std::filesystem::exists("FBOTestAsync.png.tmp"));
}

}  // namespace ara::GLBaseUnitTest::FBOTest
