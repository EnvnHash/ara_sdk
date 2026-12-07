//
// Created by user on 05.10.2020.
//

#pragma once

#include "UINodeBase/UINode.h"

namespace ara {

class Div : public UINode {
public:
    ARA_NODE_ADD_SERIALIZE_FUNCTIONS(UINodeStyle, m_divRefSize)

    Div();
    ~Div() override = default;

    bool draw(uint32_t &objId) override;
    bool drawIndirect(uint32_t &objId) override;
    void updateDrawData() override;
    void pushVaoUpdtOffsets() override;
    void parseInitPars(const UINodePars&);

protected:
    /// calculate the reference size of the ui element from the transformed quad vertices (may differ from m_size in
    /// case of content transformation of a parent element)
    void calcDivRefSize(const std::vector<DivVaoData>::iterator& dIt);
    /// scissor a quad vertex against the parent's bounds and set its (bounds limited) standard texture coordinates
    void limitQuadVertToBounds(const std::vector<DivVaoData>::iterator& dIt, const glm::vec2& stdQuadVert, int32_t ind);
    /// set the border width, radius and alias attributes (aux1.xyzw, aux2.xy)
    void setBorderVaoData(DivVaoData& v);
    /// set the mouse cursor to a window relative position. pos must outlive the call, since it may be read
    /// deferred on the main thread
    void setMouseCursorPos(const glm::vec2& pos, const glm::vec2& contentScale) const;

    static inline std::string m_objIdName = "objId";
    glm::vec2                 m_divRefSize{1.f};
};

}  // namespace ara
