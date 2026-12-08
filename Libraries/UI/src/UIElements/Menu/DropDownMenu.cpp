#include "UIElements/Menu/DropDownMenu.h"
#include "UIElements/Button/Button.h"
#include "UIWindow.h"
#include "WindowManagement/WindowManager.h"

using namespace glm;
using namespace std;

#ifdef ARA_USE_GLFW
using namespace ara::mouse;
#endif

namespace ara {

DropDownMenu::DropDownMenu() {
    setTypeName<DropDownMenu>();
    setName(getTypeName<DropDownMenu>());
    setFocusAllowed(false);
    UINode::loadStyleDefaults();
}

DropDownMenu::~DropDownMenu() {
#ifdef ARA_USE_GLFW
    getWinMan()->removeGlobalHidCb(winCb::MouseButton, this);
    if (auto uiWin = getWindow()) {
        uiWin->removeGlobalHidCb(hidEvent::MouseDownLeft, this);
        uiWin->removeGlobalHidCb(hidEvent::MouseDownRight, this);
    }
#endif
}

void DropDownMenu::init() {
    // create the button in the MenuBar which by clicked will expand the EntryList
    m_menuEntryButt = &push<Button>({ .style = getStyleClass()+".button"});
    m_menuEntryButt->setText(m_menuEntryName);
    m_menuEntryButt->setTextAlignX(align::left);
    m_menuEntryButt->setBorderWidth(1);
    m_menuEntryButt->setPadding(m_sharedRes->padding, 0.f, 0.f, 0.f);
    m_menuEntryButt->setFont("regular", 20, align::left, valign::center, m_sharedRes->colors->at(uiColors::font));
    m_menuEntryButt->setBackgroundColor(0.f, 0.f, 0.f, 0.f);

    if (m_currentEntry >= 0) {
        setEntry(m_currentEntry);
    }

    // selected
    m_menuEntryButt->setColor(m_sharedRes->colors->at(uiColors::black), state::selected);
    m_menuEntryButt->setBackgroundColor(m_sharedRes->colors->at(uiColors::highlight), state::selected);

    m_listEntryHeight = m_sharedRes->gridSize.y;

    // global MouseDown callbacks for closing the DropDownMenu
    const auto uiWin = getWindow();

    // be sure the callback exits only once
    uiWin->removeGlobalHidCb(hidEvent::MouseDownLeft, this);
    uiWin->addGlobalHidCb(hidEvent::MouseDownLeft, this, [this](hidData& data) { globalMouseDown(data); });
    uiWin->addGlobalHidCb(hidEvent::MouseDownRight, this, [this](hidData& data) { globalMouseDown(data); });

    // add a callback to listen for clicks also outside the window bounds
    // be sure the callback exits only once
#ifdef ARA_USE_GLFW
    getWinMan()->removeGlobalHidCb(winCb::MouseButton, this);
    getWinMan()->addGlobalHidCb(winCb::MouseButton, this, [this](GLFWwindow* win, int button, int action, int mods) {
        if (!m_open || m_closing) {
            return;
        }

        const auto uiWindow = getWindow();
        if (!uiWindow) {
            return;
        }

        int x, y;
        getAbsMousePos(x, y);

        if (x < uiWindow->getPosition().x || x > uiWindow->getPosition().x + uiWindow->getSize().x ||
            y < uiWindow->getPosition().y || y > uiWindow->getPosition().y + uiWindow->getSize().y) {
            uiWindow->addGlCb(this, "closeDDM", [this]() {
                close();
                return true;
            });
            uiWindow->update();  // force the gl thread to iterate
            m_closing = true;
        }
    });
#endif

    if (!getStyleClass().empty()) {
        if (m_menuEntryButt) {
            m_menuEntryButt->addStyleClass(getStyleClass() + ".actEntry");
        }

        if (m_entryList) {
            for (const auto& butt : m_entryButts) {
                butt->addStyleClass(getStyleClass() + ".entries");
            }
        }
    }
}

void DropDownMenu::open() {
    if (m_open) {
        return;
    }

    m_open  = true;
    m_state = state::selected;
    m_menuEntryButt->setSelected(true);

    // create on top of all nodes
    m_entryList = &getRoot()->push<Div>();
    m_entryList->addStyleClass(getStyleClass() + ".list");
    m_entryList->setName("DDM_EntryList");
    m_entryList->setPos(static_cast<int>(m_menuEntryButt->getWinPos().x),
                        static_cast<int>(m_menuEntryButt->getWinPos().y + static_cast<float>(m_sharedRes->gridSize.y)));
    m_entryList->setSize(200, static_cast<int>(m_entries.size()) * m_listEntryHeight);
    m_entryList->setBackgroundColor(m_sharedRes->colors->at(uiColors::background));
    m_entryList->setBorderWidth(1);
    m_entryList->setBorderColor(m_sharedRes->colors->at(uiColors::sepLine));
    m_entryList->setScissorChildren(true);

    rebuildEntryList();
}

void DropDownMenu::close() {
    m_state = state::none;
    m_menuEntryButt->setSelected(false);
    m_closing = false;

    if (m_open && m_entryList) {
        m_open = false;
        m_entryButts.clear();
        getRoot()->remove(m_entryList);

        m_entryList = nullptr;
    }
}

void DropDownMenu::mouseDown(hidData& data) {
    open();
    data.consumed = true;
}

void DropDownMenu::globalMouseDown(hidData& data) {
    // close the menu if it is open and the user clicked somewhere outside the menu
    const bool isChild          = static_cast<uint32_t>(data.objId) >= getId() &&
                                  static_cast<uint32_t>(data.objId) <= getMaxChildId();
    const bool isEntryListChild = m_entryList
                                  && static_cast<uint32_t>(data.objId) >= m_entryList->getId()
                                  && static_cast<uint32_t>(data.objId) <= m_entryList->getMaxChildId();

    if (isInited() && m_open && !isChild && !isEntryListChild) {
        close();
        if (getWindow()) {
            getWindow()->update();
        }
    }
}

void DropDownMenu::rebuildEntryList() {
    if (!m_entryList) {
        return;
    }

    m_entryButts.clear();

    int i = 0;
    for (const auto& entry : m_entries) {
        auto& butt = m_entryList->push<Button>({
            .bgColor = vec4(0.f,0.f,0.f,0.f),
            .name = "Button_" + entry.first,
            .style = getStyleClass() + ".list.button",
            .align = align::left,
            .valign = valign::top,
            .borderWidth = 0,
        });
        m_entryButts.emplace_back(&butt);  // maintain a separate list of entry button since m_entries
                                            // may contain other elements

        butt.setText(entry.first);
        butt.setTextAlignX(align::left);
        butt.setColor(m_sharedRes->colors->at(uiColors::font));
        butt.setSize(1.f, m_listEntryHeight);
        butt.setPos(0, m_listEntryHeight * i);
        butt.setFont("regular", 18, align::left, valign::center, butt.getSharedRes()->colors->at(uiColors::font));
        butt.setPadding(m_sharedRes->padding);

        butt.setClickedCb([this, entry] {
            entry.second();
            if (m_updateTitleOnClick) {
                m_menuEntryButt->setText(entry.first);
            }
            // push to window gl callbacks which are processed after next
            // iteration to have the mouseUp still find this node
            if (getWindow()) {
                getWindow()->addGlCb(this, "close", [this] {
                    close();
                    return true;
                });
                m_sharedRes->requestRedraw = true;
            }
        });

        // highlight
        butt.setBorderWidth(1, state::highlighted);
        butt.setBorderColor(m_sharedRes->colors->at(uiColors::sepLine), state::highlighted);
        butt.setColor(m_sharedRes->colors->at(uiColors::black), state::highlighted);
        butt.setBackgroundColor(m_sharedRes->colors->at(uiColors::highlight), state::highlighted);

        ++i;
    }
}

void DropDownMenu::setMenuName(const std::string& str) {
    m_menuEntryName = str;

    if (m_menuEntryButt) {
        m_menuEntryButt->setText(str);
    }

    if (getWindow()) {
        getWindow()->update();
    }
}

Button* DropDownMenu::getEntry(const std::string& name) {
    const auto ret = std::ranges::find_if(m_entryButts, [&](Button* but){ return name == but->getText(); });
    return ret != m_entryButts.end() ? *ret : nullptr;
}

void DropDownMenu::setEntry(const int32_t nr) {
    m_currentEntry = nr;
    if (nr >= m_entries.size() || !m_menuEntryButt) {
        return;
    }

    m_menuEntryButt->setText(std::next(m_entries.begin(), nr)->first);
}

}  // namespace ara
