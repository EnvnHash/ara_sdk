//
// Created by user on 05.10.2020.
//

#include <UIElements/Div.h>
#include <UIWindow.h>


using namespace std;
using namespace glm;

namespace ara {

Div::Div() {
    setTypeName<Div>();
    setName(getTypeName<Div>());
#ifndef FORCE_INMEDIATEMODE_RENDERING
    m_indDrawBlock.stdInit();
    m_drawImmediate = false;
#endif
}

void Div::updateDrawData() {
    if (m_drawImmediate) {
        if (!m_uniBlock.isInited()) {
            m_uniBlock.addVarName("m_pvm", getMVPMatPtr(), GL_FLOAT_MAT4);
            m_uniBlock.addVarName("size", &m_size[0], GL_FLOAT_VEC2);
            m_uniBlock.addVarName("zPos", &m_zPos, GL_FLOAT);
            m_uniBlock.addVarName(m_objIdName, &m_objIdMin, GL_UNSIGNED_INT);
            m_uniBlock.addVarName("borderRadius", &getBorderRadiusRel()[0], GL_FLOAT_VEC2);
            m_uniBlock.addVarName("borderWidth", &getBorderWidthRel()[0], GL_FLOAT_VEC2);
            m_uniBlock.addVarName("borderColor", &m_borderColor[0], GL_FLOAT_VEC4);
            m_uniBlock.addVarName("alias", &getBorderAliasRel()[0], GL_FLOAT_VEC2);
            m_uniBlock.addVarName("color", &m_bgColor[0], GL_FLOAT_VEC4);
            m_uniBlock.addVarName("alpha", &m_absoluteAlpha, GL_FLOAT);
        }

        m_uniBlock.update();
    } else {
        if (m_indDrawBlock.vaoData.empty()) {
            return;
        }

        auto dIt = m_indDrawBlock.vaoData.begin();

        // calculate position in normalized screen coordinates
        for (auto &it : stdQuadVertices) {
            dIt->pos = m_mvp * vec4(it * m_size, 0.f, 1.0);
            ++dIt;
        }

        dIt = m_indDrawBlock.vaoData.begin();

        calcDivRefSize(dIt);

        int i = 0;
        for (auto &it : stdQuadVertices) {
            limitQuadVertToBounds(dIt, it, i);

            dIt->color  = m_bgColor;
            dIt->aux0   = m_borderColor;
            setBorderVaoData(*dIt);
            dIt->aux2.z = m_excludeFromObjMap ? 0.f : static_cast<float>(m_objIdMin); // obsolete
            dIt->aux2.w = m_zPos; // obsolete
            dIt->aux3.x = 0.f;  // type indicator (0=Div)
            dIt->aux3.w = m_absoluteAlpha;

            ++dIt;
            ++i;
        }
    }
}

void Div::calcDivRefSize(const std::vector<DivVaoData>::iterator& dIt) {
    for (int i = 0; i < 2; i++) {
        m_divRefSize[i] = ((dIt + 3)->pos[i] - dIt->pos[i]) * 0.5f * m_viewPort[i + 2];
    }
    m_divRefSize[1] *= -1.f;
}

void Div::limitQuadVertToBounds(const std::vector<DivVaoData>::iterator& dIt, const vec2& stdQuadVert, int32_t ind) {
    limitDrawVaoToBounds(dIt, m_divRefSize, m_uvDiff, m_scIndDraw, m_viewPort);  // scissoring
    dIt->texCoord = stdQuadVert;

    if (m_uvDiff.x != 0.f || m_uvDiff.y != 0.f) {
        limitTexCoordsToBounds(&dIt->texCoord[0], ind, {1.f, 1.f}, m_uvDiff);
    }
}

void Div::setBorderVaoData(DivVaoData& v) {
    v.aux1.x = getBorderWidthRel().x;
    v.aux1.y = getBorderWidthRel().y;
    v.aux1.z = getBorderRadiusRel().x;
    v.aux1.w = getBorderRadiusRel().y;
    v.aux2.x = getBorderAliasRel().x;
    v.aux2.y = getBorderAliasRel().y;
}

void Div::setMouseCursorPos(const glm::vec2& pos, const glm::vec2& contentScale) const {
#ifdef ARA_USE_GLFW
    runOnMainThread([this, pos] {  // copy, the callback may run deferred
        glfwSetCursorPos(getWindow()->getWinHandle()->getCtx(), pos.x, pos.y);
        return true;
    });
#elif _WIN32
    glm::vec2 winOffs;
    if (getWindow()->extGetWinOffs()) winOffs = getWindow()->extGetWinOffs()();

    // in contrast to GLFW this must be relative to the screen not the window
    SetCursorPos(static_cast<int>(winOffs.x + pos.x * contentScale.x),
                 static_cast<int>(winOffs.y + pos.y * contentScale.y));
#endif
}

void Div::pushVaoUpdtOffsets() {
    if (m_indDrawBlock.drawSet) {
        m_indDrawBlock.drawSet->updtNodes.emplace_back(m_indDrawBlock.getUpdtPair());
    }
}

bool Div::draw(uint32_t& objId) {
    if (!m_uniBlock.isInited()) {
        m_uniBlock.init(m_shdr->getProgram(), "nodeData");
        updateDrawData();
    }

    m_uniBlock.bind();

    if (m_hasDepth) {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
    }

    m_shdr->begin();
    glBindVertexArray(*m_sharedRes->nullVao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    if (m_hasDepth) {
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
    }

    return true;  // count up objId
}

bool Div::drawIndirect(uint32_t& objId) {
    if (m_drawMan) {
        m_indDrawBlock.drawSet = &m_drawMan->push(m_indDrawBlock, this);
    }

    return true;  // count up objId
}

void Div::parseInitPars(const UINodePars& initData) {
    std::visit([this](auto&& argument) {
        if (argument.x != 0 || argument.y != 0) {
            setPos(argument);
        }
    }, initData.pos);

    std::visit([this](auto&& argument) {
        if (argument.x != 0 || argument.y != 0) {
            setSize(argument);
        }
    }, initData.size);

    if (initData.fgColor.has_value()) {
        Div::setColor(initData.fgColor.value());
    }
    if (initData.bgColor.has_value()) {
        Div::setBackgroundColor(initData.bgColor.value());
    }
    if (initData.borderColor.has_value()) {
        Div::setBorderColor(initData.borderColor.value());
    }
    if (initData.borderRadius.has_value()) {
        setBorderWidth(initData.borderRadius.value());
    }
    if (initData.borderRadius.has_value()) {
        setBorderRadius(initData.borderRadius.value());
    }
    if (initData.align.has_value()) {
        setAlignX(initData.align.value());
    }
    if (initData.valign.has_value()) {
        setAlignY(initData.valign.value());
    }
    if (initData.style.has_value()) {
        UINodeStyle::addStyleClass(initData.style.value());
    }
}

}  // namespace ara
