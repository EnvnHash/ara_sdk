#include "DemoView.h"
#include <UIElements/PaintImageIdMap.h>
#include <UIElements/Menu/ComboBox.h>
#include <UIElements/Slider.h>
#include <UIElements/Button/Button.h>

#include "UIElements/DataBinding/PropSlider.h"

using namespace ara;
using namespace glm;
using namespace std;

static constexpr int kPanelX = 760;

DemoView_PaintImage::DemoView_PaintImage() : DemoView("PaintImageIdMap Demo", vec4(.12f, .12f, .12f, 1.f)) {
    setName(getTypeName<DemoView_PaintImage>());
}

void DemoView_PaintImage::init() {
    setPadding(10.f);

    // Paint Image Node
    auto paintImageSize = ivec2{710, 400};

    int curY = 110;

    m_paintImage = &addPaintCanvas<PaintImage>(ivec2{20, curY}, paintImageSize, "test/test-tex.png");

    m_sizeProp = 10.f;
    addPropSlider(curY, "Size", m_sizeProp);

    // listen for changes. when listening like this, the listener must be unregistered before his destructor is called
    m_sizeProp.onPostChange([this] {
        if (m_paintImage) {
            m_paintImage->setBrushSize(m_sizeProp());
        }
    }, this);


    curY += 40;
    addPropSlider(curY, "Hard", m_hardProp);

    // listen for changes. when listening like this, the listener must be unregistered before his destructor is called
    m_hardProp.onPostChange([this] {
        if (m_paintImage) {
            m_paintImage->setBrushHardness(m_hardProp());
        }
    }, this);


    curY += 40;
    // Clear / Reset Canvas Button
    auto& clearBtn = addButton(ivec2{kPanelX, curY}, ivec2{150, 35}, "Clear Canvas");
    clearBtn.setClickedCb([this] {
        if (m_paintImage) {
            m_paintImage->clear();
        }
    });

    curY += 40;
    // Clear / Reset Canvas Button
    auto& colSel = addToggleButton(ivec2{kPanelX, curY}, ivec2{150, 35}, "Select Color");
    colSel.setToggleCb([this](const bool val) {
        if (m_paintImage) {
            m_paintImage->setMode(val ? PaintImage::mode::mask : PaintImage::mode::add);
            getSharedRes()->reqRedraw();
        }
    });

    // Add / Subtract mask mode: mutually exclusive, both may be deselected (= replace the mask)
    auto& addBtn = addToggleButton(ivec2{kPanelX + 160, curY}, ivec2{75, 35}, "Add");
    auto& subBtn = addToggleButton(ivec2{kPanelX + 245, curY}, ivec2{75, 35}, "Subtract");

    addBtn.setToggleCb([this, &subBtn](const bool val) {
        if (val && subBtn.getState() == state::selected) {
            subBtn.toggle(false);
        }
        if (m_paintImage) {
            m_paintImage->setMaskAdd(val);
        }
        getSharedRes()->reqRedraw();
    });

    subBtn.setToggleCb([this, &addBtn](const bool val) {
        if (val && addBtn.getState() == state::selected) {
            addBtn.toggle(false);
        }
        if (m_paintImage) {
            m_paintImage->setMaskSubtract(val);
        }
        getSharedRes()->reqRedraw();
    });

    curY += 40;
    addPropSlider(curY, "Toler", m_tolProp);
    m_paintImage->setTolerance(m_tolProp());

    // listen for changes. when listening like this, the listener must be unregistered before his destructor is called
    m_tolProp.onPostChange([this] {
        if (m_paintImage) {
            m_paintImage->setTolerance(m_tolProp());
        }
    }, this);
}

PropSlider& DemoView_PaintImage::addPropSlider(int y, const std::string& label, Property<float>& prop) {
    auto& slider = push<PropSlider>({
        .pos = ivec2{kPanelX, y},
        .size = ivec2{320, 26},
        .bgColor = vec4{.2f, .2f, .2f, 1.f},
        .borderRadius = 3
    });
    slider.setLabel(label);
    slider.setProp(prop);
    return slider;
}
