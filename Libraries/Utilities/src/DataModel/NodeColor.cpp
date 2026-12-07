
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

#include "NodeColor.h"
#include <color_utils.h>

using namespace std;

namespace ara::node {

Color::Color() {
    setTypeName<Color>();
    m_changeCb[cbType::postChange][this] = [this] (Node*, const string&) {
        m_rgba[3] = 1.f;

        if (m_format == "rgb") {
            for (int i = 0; i < 3; i++) {
                m_rgba[i] = m_color[i] / 255.f;
            }
        } else if (m_format == "rgba") {
            for (int i = 0; i < 4; i++) {
                m_rgba[i] = m_color[i] / 255.f;
            }
        } else if (m_format == "rgbf") {
            for (int i = 0; i < 3; i++) {
                m_rgba[i] = m_color[i];
            }
        } else if (m_format == "rgbaf") {
            for (int i = 0; i < 4; i++) {
                m_rgba[i] = m_color[i];
            }
        } else if (m_format == "hsl") {
            hsla2rgba(m_rgba.data(), fmodf(m_color[0], 360.f), m_color[1] / 100.f, m_color[2] / 100.f, 1.f);
        } else if (m_format == "hsla") {
            hsla2rgba(m_rgba.data(), fmodf(m_color[0], 360.f), m_color[1] / 100.f, m_color[2] / 100.f, m_color[3]);
        }
    };
}

bool Color::hexColor2rgba(float *rgba, const char *str) {
    int len = 0;
    if (!str || str[0] != '#') {
        return false;
    }

    str++;

    while (str[len] && ((str[len] >= '0' && str[len] <= '9') || (str[len] >= 'A' && str[len] <= 'F') ||
                        (str[len] >= 'a' && str[len] <= 'f'))) {
        len++;
    }

    if (len != 3 && len != 6) {
        return false;
    }
    if (!rgba) {
        return true;
    }

    rgba[3] = 1.f;

    if (len == 3) {  // hex code shorthand? (#FFF => #FFFFFF, #D29 => #DD2299)
        for (int i = 0, aux; i < 3; i++) {
            aux = static_cast<int>(hex2dec(str[i]));
            rgba[i] = static_cast<float>((aux << 4) | aux) / 255.f;
        }
        return true;
    }

    if (len == 6) {  // conventional
        for (int i = 0; i < 3; i++) {
            rgba[i] = static_cast<float>(hex2dec(str[i << 1]) << 4 | hex2dec(str[(i << 1) + 1])) / 255.f;
        }
        return true;
    }

    return false;
}

bool Color::hsla2rgba(float *rgba, float h, float s, float l, float a) {
    return ara::hsla2rgba(rgba, h, s, l, a);
}

}