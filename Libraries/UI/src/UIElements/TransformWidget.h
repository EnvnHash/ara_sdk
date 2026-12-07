//
// Created by user on 04.11.2021.
//

#pragma once

#include <SceneNodes/SceneNode.h>
#include <UIElements/Button/ImageButton.h>
#include <UIElements/Div.h>
#include <UIElements/Text/Label.h>
#include <Utils/TrackBallCam.h>

namespace ara {

class TransformWidget : public Div {
public:
    enum class transAlign : int { objectRelative = 0, worldRelative };

    TransformWidget();
    ~TransformWidget() override;

    void init() override;
    void translate(int j);
    void rotate(int j);
    void setTransMode(transMode m, bool updtColors = false);
    void setPlane(twPlane p);
    int  getColorIdx(int buttIdx) const;
    void setPlaneSwitcherState(transMode m, twPlane p);
    void setDisabled(bool val, bool forceStyleUpdt = false) override;
    void setVisibility(bool val);
    void highLight(bool val);
    void keyDown(hidData& data) override;
    void keyUp(hidData& data) override;
    void checkCamFlags() const;
    void checkPlaneSwitchIdx();

    void       setTransAlign(const transAlign t) { m_tRel = t; }
    void       setModelNode(SceneNode* node) { m_modelNode = node; }

    [[nodiscard]] SceneNode* getModelNode() const { return m_modelNode; }
    [[nodiscard]] twPlane    getPlaneType() const { return m_transPlane; }
    [[nodiscard]] transMode  getTransMode() const { return m_transMode; }

    void       setEnableCb(std::function<void()> f) { m_enableCb = std::move(f); }
    void       setCoarseFine(const cfState st) { m_cfState = st; }

    void       setKeyRotStep(const float fine, const float normal, const float coarse) {
        m_rotAmt[0] = fine;
        m_rotAmt[1] = normal;
        m_rotAmt[2] = coarse;
    }
    void setKeyTransStep(const float fine, const float normal, const float coarse) {
        m_transAmt[0] = fine;
        m_transAmt[1] = normal;
        m_transAmt[2] = coarse;
    }
    void setPlaneSwitchCb(std::function<void(transMode, twPlane)> f) { m_planeSwCb = std::move(f); }
    void setBlockStateChange(const bool val) { m_blockStateChange = val; }

private:
    /// call f for each (non null) arrow button, arrow label, plane switcher button and plane switcher label
    template <typename F>
    void forEachCtrl(F&& f) {
        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 4; j++) {
                if (m_arrowButts[i][j]) {
                    f(m_arrowButts[i][j]);
                }
                if (m_arrowLabels[i][j]) {
                    f(m_arrowLabels[i][j]);
                }
            }

            for (int j = 0; j < static_cast<int>(twPlane::count); j++) {
                if (m_planeSwitcher[i][j]) {
                    f(m_planeSwitcher[i][j]);
                }
            }

            if (m_psLabels[i]) {
                f(m_psLabels[i]);
            }
        }
    }

    transMode                    m_transMode         = transMode::translate;
    SceneNode*                   m_modelNode         = nullptr;
    std::pair<int, ImageButton*> m_resetButHighlight = std::make_pair(-1, nullptr);
    twPlane                      m_transPlane        = twPlane::xy;
    ImageButton*                 m_centInd           = nullptr;
    Div*                         m_buttCont          = nullptr;
    Div*                         m_planeSwitchCont   = nullptr;
    cfState                      m_cfState           = cfState::normal;
    transAlign                   m_tRel              = transAlign::objectRelative;

    bool m_mousePressed     = false;
    bool m_firstDown        = false;
    bool m_disHighlighted   = false;
    bool m_mouseInBounds    = false;
    bool m_blockStateChange = false;

    glm::mat4 m_inRm{};
    glm::mat4 m_modRotMat{};

    std::array<float, 3> m_rotAmt   = {0.1f, 1.f, 10.f};
    std::array<float, 3> m_transAmt = {0.01f, 0.1f, 1.f};
    std::array<std::string, 4> m_arrowName  = {"left", "right", "top", "bottom"};
    std::array<glm::vec4, 3>   m_colors     = {glm::vec4{1.f, 0.3f, 0.3f, 1.f}, glm::vec4{0.3f, 1.f, 0.3f, 1.f},
                                               glm::vec4{0.3f, 0.3f, 1.f, 1.f}};
    std::array<glm::vec4, 3>   m_colorsHigh = {glm::vec4{1.f, 0.6f, 0.6f, 1.f}, glm::vec4{0.6f, 1.f, 0.6f, 1.f},
                                               glm::vec4{0.6f, 0.6f, 1.f, 1.f}};
    std::array<glm::vec4, 3>   m_colorsDis  = {glm::vec4{0.6f, 0.5f, 0.5f, 1.f}, glm::vec4{0.5f, 0.6f, 0.5f, 1.f},
                                               glm::vec4{0.5f, 0.5f, 0.6f, 1.f}};
    std::array<std::array<ImageButton*, 4>, 2> m_arrowButts    = {nullptr};
    std::array<std::array<Label*, 4>, 2>       m_arrowLabels   = {nullptr};
    std::array<std::array<ImageButton*, 5>, 2> m_planeSwitcher = {nullptr};
    std::array<Label*, 2>                      m_psLabels      = {nullptr};

    std::array<std::pair<transMode, twPlane>, 6> m_psSwitchMap = {
        std::pair{transMode::translate, twPlane::xy}, std::pair{transMode::translate, twPlane::xz},
        std::pair{transMode::translate, twPlane::yz}, std::pair{transMode::rotate, twPlane::yz},
        std::pair{transMode::rotate, twPlane::xz},    std::pair{transMode::rotate, twPlane::xy}};
    int m_psSwitchMapIdx = 0;

    std::chrono::time_point<std::chrono::system_clock> m_downTp;

    std::function<void()>                   m_enableCb;
    std::function<void(transMode, twPlane)> m_planeSwCb;
};

}  // namespace ara
