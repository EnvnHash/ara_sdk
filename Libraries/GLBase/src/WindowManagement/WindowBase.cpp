//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//

#include "WindowManagement/WindowBase.h"

using namespace glm;
using namespace std;

namespace ara {

void WindowBase::init(const ivec2& pos, const ivec2& size) {
    s_mousePos                  = ivec2{};
    s_mouse_down_right_init_pos = ivec2{};

    s_windowViewport.x = static_cast<float>(pos.x);
    s_windowViewport.y = static_cast<float>(pos.y);
    s_windowViewport.z = static_cast<float>(size.x);
    s_windowViewport.w = static_cast<float>(size.y);

    s_viewPort = vec4(pos, static_cast<float>(size.x) * s_devicePixelRatio, static_cast<float>(size.y) * s_devicePixelRatio);
    s_orthoMat = ortho(0.f, static_cast<float>(size.x), static_cast<float>(size.y), 0.f);
}

// process opengl callbacks from another thread and delete them afterward if they returned true
void WindowBase::iterateGlCallbacks() {
    // callbacks may add others, which are processed the next time, so don't hold the lock while they are running
    std::unique_lock l(s_openGlCbsMtx);
    const auto openGlCbs = std::move(s_openGlCbs);
    s_openGlCbs.clear();
    l.unlock();

    for (const auto &[obj, cbs] : openGlCbs) {
        for (const auto &[name, cb] : cbs) {
            if (!cb()) {
                l.lock();
                s_openGlCbs[obj].try_emplace(name, cb);  // not finished, keep it unless it was replaced in the meantime
                l.unlock();
            }
        }
    }
}

// process hid events, received in the WinBase HID callbacks
// this function passes down HID events to the UINodes and by this assure that all UINode HID functions are called
// within the GL-context of their parent window
void WindowBase::procHid() {
    // process a copy, so the thread collecting the events is never blocked by a slow event handler
    unique_lock lock(s_procHidMtx);
    const auto events = std::move(s_hidEvents);
    s_hidEvents.clear();
    lock.unlock();

    for (const auto &func : events | views::values) {
        func();
    }
}

void WindowBase::addHidEvent(const hidEvent type, std::function<void()> func) {
    const auto keepLatestOnly = type == hidEvent::MouseMove || type == hidEvent::MouseWheel || type == hidEvent::onChar
                                || type == hidEvent::ScaleGest || type == hidEvent::SetViewport;
    unique_lock lock(s_procHidMtx);
    if (keepLatestOnly && !s_hidEvents.empty() && s_hidEvents.back().first == type) {
        s_hidEvents.back().second = std::move(func);
    } else {
        s_hidEvents.emplace_back(type, std::move(func));
    }
}

void WindowBase::procChangeWin() {
    if (s_changeWinEvents.empty()) {
        return;
    }

    unique_lock lock(s_changeWinMtx);
    for (auto &val: s_changeWinEvents | views::values) {
        if (val) {
            val();
        }
        val = nullptr;
    }
}

void WindowBase::addGlCb(void *cbName, const std::string &fName, std::function<bool()> func) {
    std::unique_lock l(s_openGlCbsMtx);
    if (!s_openGlCbs.contains(cbName)) {
        s_openGlCbs[cbName] = std::unordered_map<std::string, std::function<bool()>>();
    }
    s_openGlCbs[cbName][fName] = std::move(func);
}

bool WindowBase::hasCb(void *cbName, const std::string &fName) {
    std::unique_lock l(s_openGlCbsMtx);
    return s_openGlCbs.contains(cbName) && s_openGlCbs[cbName].contains(fName);
}

void WindowBase::eraseGlCb(void *cbName, const std::string &fName) {
    std::unique_lock l(s_openGlCbsMtx);
    if (const auto it = s_openGlCbs.find(cbName); it != s_openGlCbs.end() && s_openGlCbs[cbName].contains(fName)) {
        s_openGlCbs[cbName].erase(fName);
    }
}

void WindowBase::eraseGlCb(void *cbName) {
    std::unique_lock l(s_openGlCbsMtx);
    if (const auto it = s_openGlCbs.find(cbName); it != s_openGlCbs.end()) {
        s_openGlCbs.erase(cbName);
    }
}

void WindowBase::clearGlCbQueue() {
    std::unique_lock l(s_openGlCbsMtx);
    s_openGlCbs.clear();
}

}  // namespace ara
