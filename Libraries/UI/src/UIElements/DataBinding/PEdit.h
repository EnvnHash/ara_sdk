//
// Created by user on 08.04.2021.
//

#pragma once

#include <Property.h>
#include <UIElements/Text/UIEdit.h>

namespace ara {

template<typename T>
concept PEditPropTypeSingle = std::is_same_v<T, std::string> || std::is_same_v<T, std::filesystem::path> || std::is_integral_v<T> || std::is_floating_point_v<T>;

template<typename T>
concept PEditPropTypeVec = std::is_same_v<T, glm::vec2> || std::is_same_v<T, glm::ivec2> || std::is_same_v<T, glm::vec3> || std::is_same_v<T, glm::ivec3> || std::is_same_v<T, glm::vec4> || std::is_same_v<T, glm::ivec4>;

class PEdit : public UIEdit {
public:
    PEdit() = default;
    ~PEdit() override = default;

    template<PEditPropTypeSingle T>
    void setProp(Property<T>* prop) {
        onPreChange(prop, [this](std::any val) { setText(std::any_cast<T>(val)); });
        addEnterCb([prop](const T& txt) { *prop = txt; }, prop);
        setOnLostFocusCb([this, prop] { *prop = m_text; });
        setText((*prop)());
        if (typeid(T) != typeid(std::string) && typeid(T) != typeid(std::filesystem::path)) {
            setMinMax(prop->getMin(), prop->getMax());
            setStep(prop->getStep());
            setText(std::to_string((*prop)()));
            setUseWheel(true);
        }
    }

    template<PEditPropTypeVec T>
    void setProp(Property<T>* prop, int idx) {
        onPreChange(prop, [this, idx](std::any val) { setValue(std::any_cast<T>(val)[idx]); });
        addEnterCb([prop, idx](const std::string& txt) {
            T newVal = (*prop)();
            newVal[idx] = atoi(txt.c_str());
            *prop       = newVal;
        }, prop);

        setOnLostFocusCb([this, prop, idx] {
            T newVal = (*prop)();
            newVal[idx] = atoi(m_text.c_str());
            *prop       = newVal;
        });

        setMinMax(prop->getMin()[idx], prop->getMax()[idx]);
        setStep(prop->getStep()[idx]);
        setValue((*prop)()[idx]);
        setUseWheel(true);
    }

    void setProp(Property<glm::ivec2> *prop, int idx);
    void setProp(Property<glm::vec2> *prop, int idx);
    void setProp(Property<glm::vec3> *prop, int idx);
    void setProp(Property<glm::ivec3> *prop, int idx);

private:
    // stores the callback locally and hands the property a weak reference to it, so the
    // property drops the callback automatically once this PEdit is destroyed
    template <typename T>
    void onPreChange(Property<T> *p, std::function<void(std::any)> f) {
        m_onPreChangedCb[p] = std::make_shared<std::function<void(std::any)>>(std::move(f));
        if (p) p->onPreChange(m_onPreChangedCb[p]);
    }

    std::unordered_map<void *, std::shared_ptr<std::function<void(std::any)>>> m_onPreChangedCb;
};

}  // namespace ara::proj
