#include "PaintImage.h"
#include <UISharedRes.h>
#include <Shaders/ShaderCollector.h>
#include <ImageIO/FreeImageHandler.h>
#include <Utils/Texture.h>
#include <GLBase.h>
#include "UIWindow.h"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>

using namespace glm;
using namespace std;

namespace ara {

/// Writes the undo copies and the image file on a worker thread. Encoding a large png takes about a second, so several quick
/// changes must neither wait for each other nor write the image file, which may be watched and reloaded, each time
struct PaintImage::Saver {
    using Bitmap = std::shared_ptr<FIBITMAP>;
    using Path = std::filesystem::path;

    Saver() : m_thread([this] { run(); }) {}

    ~Saver() {
        {
            unique_lock l(m_mtx);
            m_stop = true;  // writes what is left first
        }
        m_wake.notify_all();
        m_thread.join();
    }

    void addUndoCopy(Bitmap bitmap, const Path& path) {
        unique_lock l(m_mtx);
        m_done.wait(l, [this] { return m_undoCopies.size() < m_maxQueued; });     // limits the memory usage
        m_undoCopies.emplace_back(std::move(bitmap), path);
        m_wake.notify_all();
    }

    /// replaces a not yet written older content
    void setImageFile(Bitmap bitmap, const Path& path) {
        unique_lock l(m_mtx);
        if (m_image.first && m_image.second != path) {
            l.unlock();
            flush();
            l.lock();
        }
        m_image = { std::move(bitmap), path };
        m_due = chrono::steady_clock::now() + m_delay;
        m_wake.notify_all();
    }

    /// the image file isn't written as long as this is set
    void setPainting(const bool val) {
        unique_lock l(m_mtx);
        m_painting = val;
        m_due = chrono::steady_clock::now() + m_delay;
        m_wake.notify_all();
    }

    void removeUndoCopy(const Path& path) {
        unique_lock l(m_mtx);
        std::erase_if(m_undoCopies, [&](const auto& it) { return it.second == path; });
        m_done.wait(l, [&] { return m_writing != path; });
        error_code ec;
        filesystem::remove(path, ec);
    }

    void waitForUndoCopies() {
        unique_lock l(m_mtx);
        m_done.wait(l, [this] { return m_undoCopies.empty() && !m_writingUndoCopy; });
    }

    void flush() {
        unique_lock l(m_mtx);
        ++m_flushing;
        m_wake.notify_all();
        m_done.wait(l, [this] { return m_undoCopies.empty() && !m_image.first && m_writing.empty(); });
        --m_flushing;
    }

private:
    using Job = std::pair<Bitmap, Path>;

    void run() {
        unique_lock l(m_mtx);
        while (true) {
            if (!m_undoCopies.empty()) {
                auto job = std::move(m_undoCopies.front());
                m_undoCopies.pop_front();
                write(l, std::move(job), true);
            } else if (m_image.first && (m_stop || m_flushing || (!m_painting && chrono::steady_clock::now() >= m_due))) {
                write(l, std::exchange(m_image, {}), false);
            } else if (m_stop) {
                return;
            } else if (m_image.first && !m_painting) {
                m_wake.wait_until(l, m_due);
            } else {
                m_wake.wait(l);
            }
        }
    }

    void write(std::unique_lock<std::mutex>& l, Job job, const bool isUndoCopy) {
        m_writing = job.second;
        m_writingUndoCopy = isUndoCopy;
        l.unlock();
        FBO::saveBitmap(job.first, job.second, isUndoCopy);
        job.first.reset();
        l.lock();
        m_writing.clear();
        m_writingUndoCopy = false;
        m_done.notify_all();
    }

    static constexpr auto       m_delay = 1s;
    static constexpr size_t     m_maxQueued = 16;

    std::mutex                          m_mtx;
    condition_variable                  m_wake;
    condition_variable                  m_done;
    deque<Job>                          m_undoCopies;
    Job                                 m_image;
    chrono::steady_clock::time_point    m_due;
    Path                                m_writing;
    bool                                m_writingUndoCopy = false;
    bool                                m_painting = false;
    bool                                m_stop = false;
    int                                 m_flushing = 0;
    thread                              m_thread;       // last, uses the other members
};

PaintImage::PaintImage() : m_saver(std::make_unique<Saver>()) {
    setTypeName<PaintImage>();
    setName(getTypeName<PaintImage>());
    m_maxUndoBufSize = 40;
}

PaintImage::~PaintImage() {
    if (getWindow()) {
        getWindow()->removeGlobalHidCb(hidEvent::MouseUpLeft, this);
    }
}

void PaintImage::init() {
    Image::init();

    if (m_sharedRes && m_sharedRes->shCol) {
        initPaintShader();
        initDrawMaskShader();
    }

    initFbo();
    saveState();
}

void PaintImage::initPaintShader() {
    const auto vert = ShaderCollector::getShaderHeader() + STRINGIFY(
            layout(location = 0) in vec3 position;
            uniform float size;
            uniform vec2 pos;
            out vec2 texCoord;
            void main() {
                const vec2[4] quadVertices = vec2[4](vec2(-1., -1.), vec2(1., -1.), vec2(-1., 1.), vec2(1., 1.));
                texCoord = quadVertices[gl_VertexID];
                gl_Position = vec4(quadVertices[gl_VertexID], 0.0, 1.0);
            }
        );

        const auto frag = ShaderCollector::getShaderHeader() + STRINGIFY(
            layout(location = 0) out vec4 fragColor;
            in vec2 texCoord;
            struct Brush {
                float size;
                float hardness;
                vec4 color;
                float opacity;
            };
            uniform vec2 pos;
            uniform vec4 limits;
            uniform vec2 texSize;
            uniform int masked;
            uniform sampler2D maskTex;
            layout(std140) uniform BrushBlock {
                Brush brush;
            };
            void main() {
                vec2 tc = (texCoord - pos);
                tc.y *= texSize.y / texSize.x;
                tc += pos;
                if (tc.x < limits.x || tc.x > limits.z || tc.y > limits.y || tc.y < limits.w) {
                    discard;
                }

                float dist = distance(tc, pos);
                float edge = clamp((1.0 - brush.hardness), 0.0001, 1.0);
                float maskAlpha = 1.0;
                if (bool(masked)) {
                    maskAlpha = texture(maskTex, texCoord * 0.5 + 0.5).r;
                    if (maskAlpha == 0.0) {
                        discard;
                    }
                }
                float falloff = 1.0 - smoothstep(brush.size * (1.0 - edge), brush.size, dist);
                if (falloff == 0.0) {
                    discard;
                }
                vec4 color = brush.color * maskAlpha;
                fragColor = vec4(color.rgb, brush.opacity * falloff * color.a);
            }
        );

        m_paintShader = m_sharedRes->shCol->add("paintImageShader", vert, frag);

        if (m_paintShader) {
            m_scaledBrush = m_brush.size;
            m_brushBlock.init(m_paintShader->getProgram(), "BrushBlock");
            m_brushBlock.addVarName("brush.size", &m_scaledBrush, GL_FLOAT);
            m_brushBlock.addVarName("brush.hardness", &m_brush.hardness, GL_FLOAT);
            m_brushBlock.addVarName("brush.color", &m_brush.color, GL_FLOAT_VEC4);
            m_brushBlock.addVarName("brush.opacity", &m_brush.opacity, GL_FLOAT);
        }
}

void PaintImage::initDrawMaskShader() {
    const auto vert = ShaderCollector::getShaderHeader() + STRINGIFY(
        layout(location = 0) in vec3 position;
        uniform mat4 m_pvm;\n
        uniform vec2 size;\n
        out vec2 texCoord;
        void main() {
            const vec2[4] quadVertices = vec2[4](vec2(0., 0.), vec2(1., 0.), vec2(0., 1.), vec2(1., 1.));
            texCoord = quadVertices[gl_VertexID];
            texCoord.y = 1.0 - texCoord.y;
            gl_Position = m_pvm * vec4(quadVertices[gl_VertexID] * size, 0.0, 1.0);
        }
    );

    const auto frag = ShaderCollector::getShaderHeader() + STRINGIFY(
        in vec2 texCoord;

        uniform sampler2D tex;      // GL_R8 mask texture
        uniform vec2 texelSize;      // 1.0 / textureSize(tex, 0)
        uniform float u_time;          // Elapsed time in seconds for animation
        uniform float u_thickness;     // Outline thickness in pixels (e.g., 1.5)
        uniform float u_dashSize;      // Length of each dash in pixels (e.g., 8.0)
        uniform float u_speed;         // Animation speed (e.g., 20.0)

        out vec4 FragColor;

        float sampleMask(vec2 coord) {
            if (any(lessThan(coord, vec2(0.0))) || any(greaterThanEqual(coord, vec2(1.0)))) {
                return 0.0;
            }
            return texture(tex, coord).r;
        }

        void main() {
            float center = texture(tex, texCoord).r;

            // 1. Sample neighboring pixels to detect the edge
            vec2 offset = texelSize * u_thickness;
            float top    = sampleMask(texCoord + vec2(0.0,  offset.y));
            float bottom = sampleMask(texCoord + vec2(0.0, -offset.y));
            float left   = sampleMask(texCoord + vec2(-offset.x, 0.0));
            float right  = sampleMask(texCoord + vec2( offset.x, 0.0));

            // Compute gradient magnitude (Sobel-like edge detection)
            float dx = right - left;
            float dy = top - bottom;
            float edge = clamp(length(vec2(dx, dy)) * 2.0, 0.0, 1.0);

            // Discard non-edge pixels so the underlying scene remains visible
            if (edge < 0.1) {
                discard;
            }

            // 2. Create the rotating/marching black-and-white dash pattern
            // Using (gl_FragCoord.x + gl_FragCoord.y) creates 45-degree stripes that
            // animate smoothly across both horizontal and vertical boundaries.
            float pos = (gl_FragCoord.x + gl_FragCoord.y) + (u_time * u_speed);

            // Create a crisp, anti-aliased square wave (0.0 = black, 1.0 = white)
            float wave = sin(pos * 3.14159265 / u_dashSize);
            float dash = smoothstep(-0.1, 0.1, wave);

            FragColor = vec4(vec3(dash), edge);
        }
    );

    m_drawMaskShdr = m_shCol->add("PaintImageDrawMaskShdr", vert, frag);
}

void PaintImage::initFbo() {
    if (!m_fbo) {
        m_fbo = std::make_unique<FBO>();
        m_fbo->setGlbase(getSharedRes()->glbase);
    }

    if (m_tex) {
        m_fbo->fromTexMan(m_tex);
    } else if (m_texId) {
        m_fbo->fromTex(m_texId, m_texSize.x, m_texSize.y, GL_RGBA8, 1, GL_LINEAR, GL_LINEAR);
    }
}

void PaintImage::loadImg(const bool forceReload) {
    Image::loadImg(forceReload);
    initFbo();
}

bool PaintImage::draw(uint32_t& objId) {
    Image::draw(objId);
    return maskDrawFunc(objId);
}

bool PaintImage::drawIndirect(uint32_t& objId) {
    Image::drawIndirect(objId);
    if (getSharedRes() && getSharedRes()->drawMan) {
        getSharedRes()->drawMan->pushFunc([this, objId] {
            maskDrawFunc(objId);
        });
    }

    return false;
}

bool PaintImage::maskDrawFunc(const uint32_t& objId) {
    // in case there is a mask, draw it
    if (!m_drawMaskShdr || !m_maskTex) {
        return false;
    }

    m_maskTex->bind(0);

    m_drawMaskShdr->begin();
    m_drawMaskShdr->setUniformMatrix4fv("m_pvm", getMVPMatPtr());
    m_drawMaskShdr->setUniform2fv("size", &getSize()[0]);
    m_drawMaskShdr->setUniform1i("tex", 0);
    m_drawMaskShdr->setUniform2f("texelSize", 1.f / m_maskTex->getWidthF(), 1.f / m_maskTex->getHeightF());      // 1.0 / textureSize(tex, 0)
    m_drawMaskShdr->setUniform1f("u_thickness", 1.f);
    m_drawMaskShdr->setUniform1f("u_dashSize", 8.f);
    m_drawMaskShdr->setUniform1f("u_speed", 20.f);
#ifdef ARA_USE_GLFW
    m_drawMaskShdr->setUniform1f("u_time", glfwGetTime());
#endif

    glBindVertexArray(*getSharedRes()->nullVao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    getSharedRes()->reqRedraw();

    return false;  // don't count up objId
}

void PaintImage::setSharedTexture(const std::shared_ptr<Texture>& tex) {
    m_tex = tex.get();
    initFbo();
    if (m_drawMasked) {
        initMaskTex();
    }
}

void PaintImage::setMasking(const bool val) {
    m_drawMasked = val;
    if (val) {
        initMaskTex();
    }
}

void PaintImage::initMaskTex() {
    if (!m_tex || m_tex->getWidth() <= 0 || m_tex->getHeight() <= 0) {
        return;
    }

    m_maskTex = std::make_shared<Texture>();
    m_maskTex->setGlbase(getSharedRes()->glbase);
    m_maskTex->allocate2D(m_tex->getWidth(), m_tex->getHeight(), GL_R8, GL_RED, GL_TEXTURE_2D, GL_UNSIGNED_BYTE);
    m_maskTex->setSamplerFiltering(GL_NEAREST, GL_NEAREST);
    m_maskTex->clear();
    m_mask.clear();
}

void PaintImage::mouseDown(hidData& data) {
    Image::mouseDown(data);
    if (m_paintMode != mode::colorPick && m_paintMode != mode::mask) {
        paintStroke(data.mousePosNodeRel);
    }
}

void PaintImage::mouseDrag(hidData& data) {
    Image::mouseDrag(data);
    if (m_paintMode != mode::colorPick && m_paintMode != mode::mask && data.mousePressed[mouseButt::left]) {
        paintStroke(data.mousePosNodeRel);
    }
}

void PaintImage::mouseWheel(hidData& data) {
    setCursor();
}

void PaintImage::mouseUp(hidData& data) {
    Image::mouseUp(data);
    finishStroke();
    if (m_paintMode == mode::colorPick) {
        pickColor(data.mousePosNodeRel);
    } else if (m_paintMode == mode::mask) {
        auto col = pickColor(data.mousePosNodeRel);
        colorSelect(data.mousePosNodeRel, col, m_selTolerance, m_maskAdd, m_maskSubtract);
        m_drawMasked = true;
    }
}

void PaintImage::paintStroke(const vec2& mousePos) {
    paint(mousePos);
    if (m_locked || m_unsavedStroke) {
        return;
    }

    m_unsavedStroke = true;
    m_saver->setPainting(true);
    if (getWindow()) {
        // mouseUp() is only called if the button is released above this node, but the stroke may end anywhere
        getWindow()->addGlobalHidCb(hidEvent::MouseUpLeft, this, [this](hidData&) { finishStroke(); });
    }
}

void PaintImage::finishStroke() {
    if (m_unsavedStroke) {
        m_unsavedStroke = false;
        m_saver->setPainting(false);
        saveState();
    }
}

void PaintImage::mouseIn(hidData& data) {
    Image::mouseIn(data);
    setCursor();
}

void PaintImage::mouseOut(hidData& data) {
    Image::mouseOut(data);
    resetCursor();
}

void PaintImage::paint(const vec2& mousePos) {
    if (!(m_tex || m_texId) || !m_paintShader || !m_sharedRes || m_locked) {
        return;
    }
    if (m_drawMasked && !m_maskTex) {
        return;
    }

    if (!m_fbo) {
        initFbo();
    }

    m_fbo->bind();
    m_paintShader->begin();

    glBlendEquation(m_paintMode == mode::add ? GL_FUNC_ADD : GL_FUNC_REVERSE_SUBTRACT);
    glBlendFunc(m_paintMode == mode::add ? GL_ONE : GL_SRC_ALPHA, GL_ONE);

    const vec2 fboSize{ static_cast<float>(m_fbo->getWidth()), static_cast<float>(m_fbo->getHeight()) };

    // Set uniform block
    const float sectionWidth = m_secSize.x > 0 ? static_cast<float>(m_secSize.x) : fboSize.x;
    m_scaledBrush = m_size.x > 0.f ? m_brush.size * sectionWidth * 2.f / (m_size.x * fboSize.x) : 0.f;
    m_brushBlock.update();
    m_brushBlock.bind();

    std::array transPos = { mousePos, vec2(0.0), m_size };  // relative to the node
    if (m_secSize.x != 0 && m_secSize.y != 0) {
        for (auto &it : transPos) {
            it = vec2(m_secPos) + it / m_size * vec2(m_secSize); // fbo pos in pixels
            it = vec2{ it.x / fboSize.x * 2.f - 1.f,
                        it.y / fboSize.y * -2.f + 1.f }; // normalized fbo pos
        }
    }

    m_paintShader->setUniform2f("pos", transPos[0].x, transPos[0].y);
    m_paintShader->setUniform4f("limits", transPos[1].x, transPos[1].y, transPos[2].x, transPos[2].y);
    m_paintShader->setUniform2f("texSize", static_cast<float>(m_tex->getWidth()), static_cast<float>(m_tex->getHeight()));
    m_paintShader->setUniform1i("masked", m_drawMasked);
    m_paintShader->setUniform1i("maskTex", 0);

    if (m_drawMasked) {
        m_maskTex->bind(0);
    }

    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    m_fbo->unbind();

    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    m_sharedRes->setDrawFlag(true); // Request redrawing of the UI
}

void PaintImage::setBrushSize(const float brushSize) {
    m_brush.size = brushSize;
}

void PaintImage::setBrushHardness(const float hardness) {
    m_brush.hardness = hardness;
}

void PaintImage::saveToFile(const std::filesystem::path &filename) const {
    if (!m_fbo) {
        return;
    }
    m_fbo->saveToFile(filename, 0, GL_RGBA8);
}

void PaintImage::saveState() {
    if (m_undoing || !m_fbo || m_imageFile.empty()) {
        return;
    }

    const auto p = AssetLoader::getAssetPath() / std::filesystem::path(m_imageFile);
    const auto ext = p.extension().empty() ? ".png" : p.extension().string();

    // if there were new changes after one or several undos
    // remove all entries which lie in the future after the actual entry
    if (!m_backupCopies.empty() && m_backupCopiesIt != m_backupCopies.end() - 1) {
        for (auto it = std::next(m_backupCopiesIt, 1); it != m_backupCopies.end(); ++it) {
            m_saver->removeUndoCopy(*it);
        }
        m_backupCopies.erase(std::next(m_backupCopiesIt, 1), m_backupCopies.end());
    }

    // if the undo queue is filled, delete the first element
    if (m_backupCopies.size() + 1 >= m_maxUndoBufSize) {
        m_saver->removeUndoCopy(m_backupCopies.front());
        m_backupCopies.erase(m_backupCopies.begin());
    }

    const std::string uuidCurrent = generateUUID();
    const auto currentBackupPath = AssetLoader::getAssetPath() / m_backupPath / (uuidCurrent + ext);

    // only reading back the pixels needs the GL context, encoding and writing is done on a worker thread
    const auto bitmap = m_fbo->downloadBitmap(0, GL_RGBA8);
    m_saver->addUndoCopy(bitmap, currentBackupPath);
    queueImageFile(bitmap);

    m_backupCopies.emplace_back(currentBackupPath);
    m_backupCopiesIt = m_backupCopies.end() - 1; // set the undoBufPtr to the new entry
}

void PaintImage::queueImageFile(const std::shared_ptr<FIBITMAP>& bitmap) {
    if (bitmap && !m_imageFile.empty()) {
        m_saver->setImageFile(bitmap, AssetLoader::getAssetPath() / std::filesystem::path(m_imageFile));
    }
}

void PaintImage::waitForPendingSave() {
    m_saver->flush();
}

void PaintImage::undo() {
    m_saver->waitForUndoCopies();

    if (m_backupCopies.empty() || m_backupCopiesIt == m_backupCopies.begin()) {
        return;
    }

    --m_backupCopiesIt;  // set back one entry

    restoreBackupCopy();

    for (auto &it : collectCallbacks(cbType::undo, true)) {
        it(this, "");
    }
}

void PaintImage::redo() {
    m_saver->waitForUndoCopies();

    if (m_backupCopies.empty()) {
        return;
    }

    if (m_backupCopiesIt != std::prev(m_backupCopies.end())) {
        ++m_backupCopiesIt;
        restoreBackupCopy();
    }
}

void PaintImage::restoreBackupCopy() {
    const auto& restorePath = *m_backupCopiesIt;
    if (!std::filesystem::exists(restorePath)) {
        return;
    }

    m_undoing = true;
    restoreFile(restorePath);
    m_undoing = false;

    if (m_fbo) {
        queueImageFile(m_fbo->downloadBitmap(0, GL_RGBA8));     // the image file must contain what is shown
    }
}

void PaintImage::clear() {
    if (m_tex) {
        m_tex->clear();
    }
    if (m_fbo) {
        m_fbo->clear();
    }
    saveState();
}

void PaintImage::restoreFile(const std::filesystem::path &filename) {
    // the file to restore may not be written yet
    if (!m_imageFile.empty() && filename == AssetLoader::getAssetPath() / std::filesystem::path(m_imageFile)) {
        waitForPendingSave();
    } else {
        m_saver->waitForUndoCopies();
    }
    const auto tf = m_imageFile;
    setImg(filename.string());
    loadImg(true);
    m_imageFile = tf;
    initFbo();
    if (getRoot()) {
        getRoot()->reqTreeChanged();    // the draw list still contains the old texture
    }
    if (getSharedRes()) {
        getSharedRes()->reqRedraw();
    }
}

void PaintImage::setBackupPath(const std::filesystem::path& p) {
    m_backupPath = p;
    if (const auto bp = AssetLoader::getAssetPath() / m_backupPath; !std::filesystem::exists(bp)) {
        std::filesystem::create_directory(bp);
    }
}

void PaintImage::clearBackupPath() const {
    for (const auto p = AssetLoader::getAssetPath() / m_backupPath; const auto& entry : std::filesystem::directory_iterator(p)) {
        std::filesystem::remove_all(entry.path());
    }
}

std::optional<ivec2> PaintImage::getMousePosInTexPixSpace(const Texture* tex, const vec2& mousePos) {
    const auto width = tex->getWidth();
    const auto height = tex->getHeight();
    if (width <= 0 || height <= 0) {
        return std::nullopt;
    }

    // Convert mouse position to pixel coordinates in the texture
    const auto x = mousePos.x / getSize().x * static_cast<float>(width);
    const auto y = (1.f - mousePos.y / getSize().y) * static_cast<float>(height);

    // Clamp to valid range
    return ivec2{
        std::max(0.f, std::min(static_cast<float>(width) - 1.f, x)),
        std::max(0.f, std::min(static_cast<float>(height) - 1.f, y))
    };
}

vec4 PaintImage::pickColor(const vec2& mousePos) {
    const auto tex = getTexture();
    if (!tex) {
        return {};
    }

    const auto mp = getMousePosInTexPixSpace(tex, mousePos);
    if (mp == std::nullopt) {
        return {};
    }

    // Create a temporary FBO to read from the texture
    FBO readFbo;
    readFbo.setGlbase(getSharedRes()->glbase);
    readFbo.fromTex(tex->getId(), static_cast<int32_t>(tex->getWidth()), static_cast<int32_t>(tex->getHeight()), GL_RGBA8, 1, GL_NEAREST, GL_NEAREST);
    readFbo.bind();

    // Read the pixel color using glReadPixels
    std::array<GLubyte, 4> pixelData{};
    glReadPixels(mp.value().x, mp.value().y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixelData.data());
    readFbo.unbind();

    // Store the picked color (normalize to 0-1 range)
    m_pickColor = vec4(
        static_cast<float>(pixelData[0]) / 255.f,
        static_cast<float>(pixelData[1]) / 255.f,
        static_cast<float>(pixelData[2]) / 255.f,
        static_cast<float>(pixelData[3]) / 255.f
    );

    return m_pickColor;
}

float PaintImage::color_distance(const u8vec4 c1, const u8vec4 c2) noexcept {
    const glm::vec3 rgb1(c1.r, c1.g, c1.b);
    const glm::vec3 rgb2(c2.r, c2.g, c2.b);

    // glm::distance computes length(rgb1 - rgb2) in [0, 441.67].
    // Dividing by sqrt(3) maps it directly onto.
    constexpr float inv_sqrt3 = 0.577350269f;
    return glm::distance(rgb1, rgb2) * inv_sqrt3;
}

// Calculates mask opacity (0-255) for a pixel given its distance to target
uint8_t PaintImage::evaluate_pixel(const u8vec4 target, const u8vec4 current, const WandOptions& opts) noexcept {
    return falloff(color_distance(target, current), opts.tolerance, opts.anti_alias);
}

uint8_t PaintImage::falloff(const float dist, const float tolerance, const bool antiAlias) noexcept {
    if (dist > tolerance) {
        return 0;
    }
    if (!antiAlias || tolerance <= 0.0f) {
        return 255;
    }

    // Smooth falloff in the outer 15% of the tolerance band
    const float alpha = 1.0f - smoothstep(tolerance * 0.85f, tolerance, dist);
    return static_cast<uint8_t>(glm::round(alpha * 255.0f));
}

void PaintImage::colorSelect(const vec2& mousePos, vec4& col, const float tolerance, const bool add, const bool subtract) {
    constexpr float inv_sqrt3 = 0.577350269f;
    const WandOptions opts {
        .tolerance = glm::clamp(tolerance, 0.f, 1.f) * 255.f * inv_sqrt3,
        .contiguous = true,
        .anti_alias = true,
    };
    const u8vec4 target(col * 255.f);
    selectRegion(mousePos, [&](u8vec4, const u8vec4 pixel) {
        return evaluate_pixel(target, pixel, opts);
    }, add, subtract);
}

void PaintImage::selectRegion(const vec2& mousePos, const std::function<uint8_t(u8vec4, u8vec4)>& evaluate,
                              const bool add, const bool subtract) {
    const auto tex = getTexture();
    if (!m_fbo || !tex) {
        return;
    }

    const ivec2 size{ m_fbo->getWidth(), m_fbo->getHeight() };
    const auto seed = getMousePosInTexPixSpace(tex, mousePos);
    if (!seed || glm::any(greaterThanEqual(*seed, size))) {
        return;
    }

    std::vector<u8vec4> pixels(static_cast<size_t>(size.x) * static_cast<size_t>(size.y));
    m_fbo->download(pixels.data(), GL_RGBA8, GL_RGBA);

    const auto seedPixel = pixels[static_cast<size_t>(seed->y) * size.x + seed->x];
    setMask(floodFillMask(size, *seed, [&](const size_t index) {
        return evaluate(seedPixel, pixels[index]);
    }, add, subtract));
}

std::vector<uint8_t> PaintImage::floodFillMask(const ivec2 size, const ivec2 seed, const std::function<uint8_t(size_t)>& evaluate,
                                               const bool add, const bool subtract) const {
    const auto width = static_cast<size_t>(size.x);
    const auto rowStride = (width + 3) & ~static_cast<size_t>(3);
    std::vector<uint8_t> mask(rowStride * size.y, 0);
    std::vector<bool> visited(width * size.y, false);
    std::vector<size_t> stack;

    const auto addIfSelected = [&](const size_t index) {
        if (visited[index]) {
            return;
        }
        visited[index] = true;
        if (const auto opacity = evaluate(index); opacity > 0) {
            mask[index / width * rowStride + index % width] = opacity;
            stack.push_back(index);
        }
    };

    addIfSelected(seed.y * width + seed.x);
    while (!stack.empty()) {
        const auto index = stack.back();
        stack.pop_back();
        const auto x = index % width;
        const auto y = index / width;
        if (x > 0) {
            addIfSelected(index - 1);
        }
        if (x + 1 < width) {
            addIfSelected(index + 1);
        }
        if (y > 0) {
            addIfSelected(index - width);
        }
        if (y + 1 < static_cast<size_t>(size.y)) {
            addIfSelected(index + width);
        }
    }

    const bool hasMask = m_mask.size() == mask.size();
    if (subtract && !add && !hasMask) {
        return std::vector<uint8_t>(mask.size(), 0); // nothing to subtract from
    }
    if ((!add && !subtract) || !hasMask) {
        return mask;
    }

    if (add) {
        for (size_t i = 0; i < mask.size(); ++i) {
            mask[i] = std::max(mask[i], m_mask[i]);
        }
    } else {
        for (size_t i = 0; i < mask.size(); ++i) {
            mask[i] = static_cast<uint8_t>((m_mask[i] * (255 - mask[i]) + 127) / 255);
        }
    }

    return mask;
}

void PaintImage::setMask(const std::vector<uint8_t>& mask) {
    setMasking(true); // (re)creates m_maskTex with the size of m_tex
    if (!m_maskTex) {
        return;
    }
    m_maskTex->setFiltering(GL_NEAREST, GL_NEAREST);
    m_maskTex->upload(mask.data());
    m_mask = mask;
    getSharedRes()->reqRedraw();
}

void PaintImage::setCursor() {
#ifdef ARA_USE_GLFW
    if (m_paintMode == mode::colorPick || m_paintMode == mode::mask) {
        getSharedRes()->winHandle->setMouseCursor(WinMouseIcon::crossHair);
    } else {
        setCircleCursor();
    }
#endif
}

void PaintImage::setCircleCursor() {
#ifdef ARA_USE_GLFW
    const auto glfwWin = getWindow()->getWinHandle();
    resetCursor();
    auto* cursor = GLFWWindow::createCircularMouseCursor(static_cast<int>(m_brush.size * getParentContentScale().x), {0.7f, 0.7f, 0.7f, 0.6f});
    if (!cursor) {
        LOGE << "quit setCircleCursor";
        return;
    }
    glfwSetCursor(static_cast<GLFWwindow*>(glfwWin->getWin()), cursor);
    m_cursor = cursor;
#endif
}

void PaintImage::resetCursor() {
#ifdef ARA_USE_GLFW
    getSharedRes()->winHandle->setMouseCursor(WinMouseIcon::arrow);
    if (m_cursor) {
        glfwDestroyCursor(m_cursor);
        m_cursor = nullptr;
    }
#endif
}

void PaintImage::setShowMask(const bool& val) {
    m_showMask = val;
    if (val) {
        if (!m_maskUiImg) {
            m_maskUiImg = &push<Image>(UINodePars{
                .pos = ivec2{0,0},
                .size = vec2{1.f, 1.f}
            });
        }
        if (m_maskTex) {
            m_maskUiImg->setTexId(m_maskTex->getId(), m_maskTex->getWidth(), m_maskTex->getHeight(), 8);
        }
    }
}

} // namespace ara
