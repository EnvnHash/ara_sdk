#pragma once

#include "UIElements/Image.h"
#include <Utils/FBO.h>
#include <Utils/UniformBlock.h>
#include <memory>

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
    mode& getMode() { return m_paintMode; }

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
    /// mask mode: following color selections are added to the current mask. Disables subtract
    void setMaskAdd(bool val) { m_maskAdd = val; if (val) m_maskSubtract = false; }
    /// mask mode: following color selections are subtracted from the current mask. Disables add
    void setMaskSubtract(bool val) { m_maskSubtract = val; if (val) m_maskAdd = false; }
    void setCursor();

    void                    colorSelect(const glm::vec2& mousePos, glm::vec4& col, float tolerance, bool add = false, bool subtract = false);
    glm::vec4               pickColor(const glm::vec2& mousePos);
    [[nodiscard]] glm::vec4 getPickColor() const { return m_pickColor; }
    void                    saveToFile(const std::filesystem::path &filename) const;
    virtual void            setSharedTexture(const std::shared_ptr<Texture>& tex);

    [[nodiscard]] const std::vector<std::filesystem::path>& getBackupCopies() const { return m_backupCopies; }
    void restoreFile(const std::filesystem::path &filename);

    /// saveState() only queues the files, they are written on a worker thread: the undo copies at once, the image file after
    /// there was no further change for a moment. This writes everything now and blocks until it is finished.
    void waitForPendingSave();

protected:
    struct Saver;   // a struct, otherwise UINodeFactory would register it

    /// writes the actual content to the image file, see waitForPendingSave()
    void queueImageFile(const std::shared_ptr<FIBITMAP>& bitmap);
    static float color_distance(glm::u8vec4 c1, glm::u8vec4 c2) noexcept;
    static uint8_t evaluate_pixel(glm::u8vec4 target, glm::u8vec4 current, const WandOptions& opts) noexcept;

    /// Mask opacity (0-255) for a distance to the selection target: 0 outside the tolerance, smooth falloff
    /// in the outer 15% of the tolerance band if antiAlias is set
    static uint8_t falloff(float dist, float tolerance, bool antiAlias = true) noexcept;

    /// Contiguous flood fill starting at seed. evaluate(pixelIndex) returns the mask opacity of a pixel,
    /// 0 = not selected. Returns a 1 byte per pixel mask with rows padded to 4 bytes (as Texture::upload expects)
    /// add: the result is united with the current mask (per pixel maximum)
    /// subtract: the result is removed from the current mask (current * (1 - new))
    /// if neither is set the plain flood fill result is returned. Without a current mask of matching size,
    /// add returns the plain result and subtract an empty mask
    std::vector<uint8_t> floodFillMask(glm::ivec2 size, glm::ivec2 seed, const std::function<uint8_t(size_t)>& evaluate,
                                       bool add = false, bool subtract = false) const;

    /// Magic wand: flood fills from the pixel at mousePos and sets the result as the mask.
    /// evaluate(seedPixel, pixel) returns the mask opacity of a pixel, 0 = not selected
    void selectRegion(const glm::vec2& mousePos, const std::function<uint8_t(glm::u8vec4, glm::u8vec4)>& evaluate,
                      bool add = false, bool subtract = false);

    /// uploads a mask created by floodFillMask and enables masked painting
    void setMask(const std::vector<uint8_t>& mask);
    std::optional<glm::ivec2> getMousePosInTexPixSpace(const Texture* tex, const glm::vec2& mousePos);
    virtual void initFbo();
    void initMaskTex();
    virtual void paint(const glm::vec2& mousePos);
    /// paints and marks the image as changed. Nothing is stored before the stroke is finished
    void paintStroke(const glm::vec2& mousePos);
    /// called when the mouse button is released: saves the image once if it was painted on
    void finishStroke();
    /// shows the actual entry of the undo queue and writes it to the image file
    void restoreBackupCopy();
    void setCircleCursor();
    void resetCursor();

    Brush                                           m_brush{};
    std::unique_ptr<FBO>                            m_fbo;
    Shaders*                                        m_paintShader = nullptr;
    Shaders*                                        m_drawMaskShdr = nullptr;
    UniformBlock                                    m_brushBlock{};
    float                                           m_scaledBrush{};
    float                                           m_selTolerance=0.8f;
    bool                                            m_locked{};
    bool                                            m_unsavedStroke{};
    bool                                            m_showMask{};
    Image*                                          m_maskUiImg{};
    mode                                            m_paintMode = mode::add;
    std::vector<std::filesystem::path>              m_backupCopies;
    std::vector<std::filesystem::path>::iterator    m_backupCopiesIt;
    std::filesystem::path                           m_backupPath;
    glm::vec4                                       m_pickColor{0.f};
    std::shared_ptr<Texture>                        m_maskTex;
    bool                                            m_drawMasked = false;
    bool                                            m_maskAdd = false;
    bool                                            m_maskSubtract = false;
    std::vector<uint8_t>                            m_mask;     // CPU copy of m_maskTex content (rows padded to 4 bytes)

#ifdef ARA_USE_GLFW
    GLFWcursor*                                     m_cursor{};
#endif

    // declared last so it is destroyed (and thereby joined) first
    std::unique_ptr<Saver>                          m_saver;
};

} // namespace ara
