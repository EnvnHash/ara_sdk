//
// Created by user on 01.03.2021.
//

#include "Dialoges/InfoDialog.h"
#include "UIElements/Button/Button.h"
#include "UIElements/Text/Label.h"
#include <UIApplication.h>



using namespace std;
using namespace std::chrono;

/**
 * InfoDialog meant to be opened and close only via a UIApplication instance
 */

namespace ara {

InfoDialog::InfoDialog(const UIWindowParams& params) : UIWindow(params) {
    setEnableWindowResizeHandles(false);
    setEnableMenuBar(false);
    setMinStayTime(params.minStayTime);
    setAutoClose(params.autoCloseAfter);

    auto& base = getRootNode()->push<Div>();
    base.addStyleClass("infoDiag");
    base.setPadding(10.f);
    base.setBorderWidth(1);
    base.setBorderColor(110.f / 255.f, 110.f / 255.f, 110.f / 255.f, 1.f);
    base.setBackgroundColor(30.f / 255.f, 30.f / 255.f, 30.f / 255.f, 1.f);

    m_msgLabel = &base.push<Label>();
    m_msgLabel->addStyleClass("infoDiag.message");
    m_msgLabel->setName("InfoDialogMessage");
    if (!m_infoMsg.empty()) m_msgLabel->setText(m_infoMsg);

    m_okButton = &base.push<Button>();
    m_okButton->addStyleClass("infoDiag.okButt");
    m_okButton->setVisibility(false);
    m_okButton->addMouseClickCb([this](hidData& data) {
        m_glbase->runOnMainThread([this] {
            close(m_confirmCb);
            return true;
        });
    });

    m_cancelButton = &base.push<Button>();
    m_cancelButton->addStyleClass("infoDiag.cancelButt");
    m_cancelButton->setVisibility(false);
    m_cancelButton->addMouseClickCb([this](hidData& data) {
        closeAsync();
    });

    addGlobalHidCb(hidEvent::MouseDownLeft, this, [this](hidData&) {
        if (m_diagType == infoDiagType::info){
            closeAsync();
        }
    });

    m_creationTime = system_clock::now();
    setAutoClose();
}

void InfoDialog::open(const bool isModal) {
    setModal(isModal);
    m_creationTime = system_clock::now();
    setAutoClose();

#ifdef ARA_USE_GLFW
    GLFWWindow::setFloating(isModal);
#endif
    UIWindow::open();
}

void InfoDialog::closeAsync() {
    m_glbase->runOnMainThread([this] {
        close(m_cancelCb);
        return true;
    });
}

void InfoDialog::close(const std::function<bool()>& cb) {
    // check how long the window has been open
    if (auto openTime = duration_cast<milliseconds>(system_clock::now() - m_creationTime);
        openTime.count() > m_minStayTime) {
        addCloseEvent(cb);
    } else {
        std::thread([this, cb, openTime] {
            this_thread::sleep_for(milliseconds(m_minStayTime - openTime.count()));
            m_glbase->runOnMainThread([this, cb] {
                addCloseEvent(cb);
                return true;
            });
        }).detach();
    }
}

void InfoDialog::addCloseEvent(const std::function<bool()> &cb) {
    // this will be called only from the eventloop
    bool closeAndRemove = true;

    hide();  // immediately hide the window, so the user knows his interaction was received

    if (m_diagType == infoDiagType::info || m_diagType == infoDiagType::warning || m_diagType == infoDiagType::error) {
        if (m_closeCb) {
            m_closeCb();
        }
        if (cb) {
            closeAndRemove = cb();
        }
    } else if (m_diagType == infoDiagType::confirm) {
        if (cb) {
            closeAndRemove = cb();
        }
    }

    if (closeAndRemove) {
        UIWindow::close(true);
        if (m_removeCb) {
            m_removeCb();
        }
    }
}

void InfoDialog::setAutoClose() {
    if (m_autoCloseTime > 0) {
        std::thread([this] {
            std::this_thread::sleep_for(milliseconds(m_autoCloseTime));
            closeAsync();
        }).detach();
    }
}

void InfoDialog::setType(const infoDiagType tp) {
    m_diagType = tp;
    if (!m_msgLabel) return;
    m_msgLabel->clearStyles();
    m_msgLabel->addStyleClass("infoDiag.message");

    switch (tp) {
        case infoDiagType::info:
            m_msgLabel->addStyleClass("infoDiag.message.info");
            m_okButton->setVisibility(false);
            m_okButton->setX(0.f);
            m_cancelButton->setVisibility(false);
            break;
        case infoDiagType::confirm:
            m_msgLabel->addStyleClass("infoDiag.message.error");
            m_okButton->setVisibility(true);
            m_okButton->setX(65);
            m_cancelButton->setVisibility(true);
            m_cancelButton->setX(-65);
            break;
        case infoDiagType::warning:
            m_msgLabel->addStyleClass("infoDiag.message.warning");
            m_okButton->setVisibility(false);
            m_cancelButton->setVisibility(false);
            break;
        case infoDiagType::error:
            m_msgLabel->addStyleClass("infoDiag.message.error");
            m_okButton->setVisibility(true);
            m_okButton->setX(0.f);
            m_cancelButton->setVisibility(false);
            break;
        case infoDiagType::cancel:
            m_msgLabel->addStyleClass("infoDiag.message.error");
            m_okButton->setVisibility(false);
            m_cancelButton->setVisibility(true);
            m_cancelButton->setX(0.f);
            break;
        default: break;
    }

    m_sharedRes.setDrawFlag();
}

void InfoDialog::setInfoMsg(const std::string& msg) {
    m_infoMsg = msg;
    if (m_msgLabel) {
        m_msgLabel->setText(msg);
    }
}

}  // namespace ara