#pragma once

#include "UIElements/Image.h"
#include <Utils/FBO.h>
#include <Utils/UniformBlock.h>

namespace ara {

class PaintImage : public Image {
public:
    enum class mode : int32_t { add=0, subtract, colorPick, mask };
    struct Brush {
        float size = 10.0f;
        float hardness = 0.5f;
        glm::vec4 color = glm::vec4(1.0f);
        float opacity = 1.0f;
    };
    struct DispatchIndirectCommand {
        GLuint num_groups_x;
        GLuint num_groups_y;
        GLuint num_groups_z;
    };
    struct WandOptions {
        float tolerance = 32.0f;   // 0.0 to 255.0
        bool contiguous = true;    // True = connected pixels only; False = global color match
        bool anti_alias = true;    // Softens edges based on distance falloff
    };

    PaintImage();
    ~PaintImage() override;

    void init() override;
    virtual void initPaintShader();
    void initColorMaskShader();
    void initDrawMaskShader();

    bool draw(uint32_t& objId) override;
    bool drawIndirect(uint32_t& objId) override;
    virtual bool maskDrawFunc(const uint32_t& objId);

    void mouseDown(hidData& data) override;
    void mouseDrag(hidData& data) override;
    void mouseWheel(hidData& data) override;
    void mouseUp(hidData& data) override;
    void mouseIn(hidData& data) override;
    void mouseOut(hidData& data) override;

    void undo() override;
    void redo() override;
    void saveState() override;
    virtual void clear();
    void clearBackupPath() const;

    Brush& getBrush() { return m_brush; }

    void lock(const bool val) { m_locked = val; }
    void loadImg(bool forceReload) override;

    void setShowMask(const bool& val);
    void setBrush(const Brush& brush) { m_brush = brush; }
    void setMode(const mode& mode) { m_paintMode = mode; }
    void setTolerance(const float& val) { m_selTolerance = val; }
    void setBackupPath(const std::filesystem::path& p);
    void setBrushSize(float brushSize);
    void setBrushHardness(float hardness);
    void setMasking(bool val);
    void setCursor();

    void                    colorSelect(const glm::vec2& mousePos, glm::vec4& col, float tolerance);
    void                    colorSelectGPU(const glm::vec2& mousePos, glm::vec4& col, float tolerance);
    void                    colorSelectCPU(const glm::vec2& mousePos, glm::vec4& col, float tolerance);
    glm::vec4               pickColor(const glm::vec2& mousePos);
    [[nodiscard]] glm::vec4 getPickColor() const { return m_pickColor; }
    void                    saveToFile(const std::filesystem::path &filename) const;
    virtual void            setSharedTexture(const std::shared_ptr<Texture>& tex);

    [[nodiscard]] const std::vector<std::filesystem::path>& getBackupCopies() const { return m_backupCopies; }
    void restoreFile(const std::filesystem::path &filename);

protected:
    static std::span<const glm::u8vec4> as_rgba_span(const std::vector<uint8_t>& buffer) noexcept {
        assert(buffer.size() % sizeof(glm::u8vec4) == 0 && "Buffer size must be a multiple of 4 bytes");
        return {
            reinterpret_cast<const glm::u8vec4*>(buffer.data()), buffer.size() / sizeof(glm::u8vec4)
        };
    }

    static float color_distance(glm::u8vec4 c1, glm::u8vec4 c2) noexcept;
    static uint8_t evaluate_pixel(glm::u8vec4 target, glm::u8vec4 current, const WandOptions& opts) noexcept;
    std::optional<glm::ivec2> getMousePosInTexPixSpace(const Texture* tex, const glm::vec2& mousePos);
    virtual void initFbo();
    void initMaskTex();
    virtual void paint(const glm::vec2& mousePos);
    void setCircleCursor();
    void resetCursor();

    Brush                                           m_brush{};
    std::unique_ptr<FBO>                            m_fbo;
    std::shared_ptr<Texture>                        m_ownedTex;
    Shaders*                                        m_paintShader = nullptr;
    Shaders*                                        m_colMaskPropagateShdr = nullptr;
    Shaders*                                        m_colMaskIndirUpdtShdr = nullptr;
    Shaders*                                        m_drawMaskShdr = nullptr;
    UniformBlock                                    m_brushBlock{};
    float                                           m_scaledBrush{};
    float                                           m_selTolerance=0.8f;
    bool                                            m_locked{};
    bool                                            m_showMask{};
    Image*                                          m_maskUiImg{};
    int32_t                                         m_maskSeedReadIdx{};
    mode                                            m_paintMode = mode::add;
    std::vector<std::filesystem::path>              m_backupCopies;
    std::vector<std::filesystem::path>::iterator    m_backupCopiesIt;
    std::filesystem::path                           m_backupPath;
    glm::vec4                                       m_pickColor{0.f};
    std::array<std::shared_ptr<Texture>, 2>         m_maskTex;
    std::shared_ptr<Texture>                        m_maskTexCpu;
    bool                                            m_drawMasked = false;

    GLuint                                          m_atomicBuffer = 0;
    GLuint                                          m_indirectBuffer = 0;

    static constexpr bool                           m_useGpuColSel = false;
#ifdef ARA_USE_GLFW
    GLFWcursor*                                     m_cursor{};
#endif
};

} // namespace ara
