#include "DemoView.h"
#include <UIElements/Button/Button.h>
#include <UIElements/PaintImage.h>

using namespace ara;
using namespace glm;
using namespace std;
using namespace ara;

DemoView::DemoView(const std::string &title, const vec4 bk_color) {
    setName(getTypeName<DemoView>());
    UINodeStyle::setBackgroundColor(bk_color);
    setPadding(20.f);

    m_label = &push<Label>({ .size = ivec2{400,60} });
    m_label->setFont("regular", 28, align::left, valign::top, m_textcolor);
    m_label->setText(title);

    m_canReceiveDrag=true;
}

Button& DemoView::addButton(const ivec2& pos, const ivec2& size, const std::string& text) {
    auto& btn = push<Button>(UINodePars{
        .pos = pos,
        .size = size,
        .fgColor = vec4{1.f, 1.f, 1.f, 1.f},
        .bgColor = vec4{.3f, .3f, .3f, 1.f},
        .borderWidth = 1,
        .borderRadius = 4,
        .borderColor = vec4{.5f, .5f, .5f, 1.f},
    });
    btn.setText(text);
    btn.setFontSize(15);
    btn.setFontType("regular");
    return btn;
}

Button& DemoView::addToggleButton(const ivec2& pos, const ivec2& size, const std::string& text) {
    auto& btn = addButton(pos, size, text);
    btn.setIsToggle(true);
    btn.setBackgroundColor(0.2f, 0.2f, 0.2f, 1.f, state::selected);
    return btn;
}

void DemoView::initPaintCanvas(PaintImage& img, const std::string& file) {
    img.setImg(file, 1);
    img.setBrush(PaintImage::Brush{
        .size = 10.f,
        .hardness = 0.5f,
        .color = vec4(1.f, 1.f, 1.f, 1.f),
        .opacity = 1.0f
    });
}
