#pragma once

#include <Asset/AssetFont.h>
#include <Asset/FontList.h>
#include <Dialoges/FloatingMenuDialog.h>
#include <UIElements/Button/ImageButton.h>
#include <UIElements/DataBinding/List.h>
#include <UIElements/Menu/ComboBox.h>
#include <UIElements/ScrollView.h>
#include <UIElements/Text/Label.h>
#include <UIElements/UITable.h>

#include "DataBindingTestNode.h"
#include "Transitions/Carrousel.h"

namespace ara {

class PaintImage;

class DemoView : public Div {
public:
    DemoView(const std::string &title, glm::vec4 bk_color);

protected:
    /// grey push button with a regular 15px font
    Button&             addButton(const glm::ivec2& pos, const glm::ivec2& size, const std::string& text);
    /// grey toggle button, darker when selected
    Button&             addToggleButton(const glm::ivec2& pos, const glm::ivec2& size, const std::string& text);

    /// bordered black PaintImage (or derived) canvas showing the given image file
    template <typename T>
    T& addPaintCanvas(const glm::ivec2& pos, const glm::ivec2& size, const std::string& file) {
        auto& img = push<T>(UINodePars{
            .pos = pos,
            .size = size,
            .bgColor = glm::vec4{0.f, 0.f, 0.f, 1.f},
            .borderWidth = 2,
            .borderRadius = 4,
            .borderColor = glm::vec4{0.3f, 0.3f, 0.3f, 1.f},
        });
        initPaintCanvas(img, file);
        return img;
    }

private:
    static void                 initPaintCanvas(PaintImage& img, const std::string& file);

    Label*                      m_label=nullptr;
    glm::vec4                   m_textcolor=glm::vec4{1.f};
};

class DemoView_Carrousel : public DemoView {
public:
    DemoView_Carrousel();
    void                init() override;
    void                addCarrousel(CarrouselMode cm, int yOffs);
};

class DemoView_Collapsibles : public DemoView {
public:
    DemoView_Collapsibles();
    void                init() override;
private:
    ComboBox*           m_combo = nullptr;
    Node                m_node;
};

class DemoView_DataBinding : public DemoView {
public:
    DemoView_DataBinding();
    void                init() override;
    void                setupNodeEdit();
    void                setupPropertyEdit();
    void                setupNumberEdit();
private:
    Property<float>     m_prop {0.f, 0.f, 1.f, 0.1f};   // create a property {default-value, min, max, step}
    DataBindingTestNode m_node;
    int32_t             m_int{};
};

class DemoView_Edit : public DemoView {
public:
    DemoView_Edit();
    void                init() override;

    TypoGlyphMap*	tfont=nullptr;
private:
    Shaders* m_glyphShader=nullptr;
};

#ifndef __ANDROID__
class DemoView_FloatingMenu : public DemoView {
public:
    DemoView_FloatingMenu();
    void                init() override;
};
#endif

class DemoView_MouseCursor : public DemoView {
public:
    DemoView_MouseCursor();
    void init() override;
    void mouseIn(hidData &data) override;
    void mouseOut(hidData &data) override;
    GLFWcursor* m_cursor{};
};

class DemoView_Resizable : public DemoView {
public:
    DemoView_Resizable();
    void init() override;
};

class DemoView_ScrollView : public DemoView {
public:
    DemoView_ScrollView();
    void                init() override;
    ScrollView*	ui_SV=nullptr;
};

class DemoView_ScrollView_2 : public DemoView {
public:
    DemoView_ScrollView_2();

    UITable&    addTable();
    UITable&    addNestedTable(ScrollView* node);
    void        addLabels(UITable& nt);
    void        init() override;
};

class DemoView_ScrollView_3 : public DemoView {
public:
    class Unit : public Div {
    public:
        Unit(): Div() {}
        void            init() override;
        std::string		m_Title;
    };

    DemoView_ScrollView_3();

    void                init() override;
    ScrollView*	ui_SV=nullptr;
};

class DemoView_ScrollViewList : public DemoView {
public:
    DemoView_ScrollViewList();
    void                init() override;
    void                addStringList();
    void                addVectorInt();
    void                addPropertyList();
    void                addCustomUIList();

    List<std::list<std::string>>*   m_list=nullptr;
    ListProperty<std::string>       m_data3;
};

class DemoView_Spinner : public DemoView {
public:
    DemoView_Spinner();
    void                init() override;
};

class DemoView_Table : public DemoView {
public:
    DemoView_Table();
    void                init() override;
    UITable*			ui_Table=nullptr;
    glm::vec4           m_textColor{1.f};
};

class DemoView_Table_2 : public DemoView {
public:
    DemoView_Table_2();
    void                init() override;
    UITable*		    ui_Table=nullptr;
};

class DemoView_Resources : public DemoView {
public:
    DemoView_Resources();
    void                init() override;

private:
    Image*              m_img=nullptr;
    FontList   	        fontList;
    Shaders*            m_glyphShader=nullptr;
};

class DemoView_ZoomView : public DemoView {
public:
    DemoView_ZoomView();
    void                init() override;
};

class PaintImageIdMap;
class PropSlider;

class DemoView_PaintImageIdMap : public DemoView {
public:
    DemoView_PaintImageIdMap();
    void                init() override;

private:
    PaintImageIdMap* m_paintImage = nullptr;

    ComboBox*        m_brushCombo = nullptr;
    ComboBox*        m_visCombo = nullptr;
    Label*           m_sizeLabel = nullptr;
    Property<float> m_prop {15.f, 3.f, 100.f, 1.0f};   // create a property {default-value, min, max, step}
};

class DemoView_PaintImage : public DemoView {
public:
    DemoView_PaintImage();
    void                init() override;

private:
    PropSlider&         addPropSlider(int y, const std::string& label, Property<float>& prop);

    PaintImage*     m_paintImage = nullptr;
    Property<float> m_sizeProp {15.f, 3.f, 100.f, 1.0f};   // create a property {default-value, min, max, step}
    Property<float> m_hardProp {0.5f, 0.f, 1.f, 0.01f};   // create a property {default-value, min, max, step}
    Property<float> m_tolProp {0.01f, 0.f, 1.f, 0.001f};   // create a property {default-value, min, max, step}
};

}
