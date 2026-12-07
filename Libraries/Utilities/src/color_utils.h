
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

#pragma once

#include <cmath>

namespace ara {

/// convert hsla to rgba. rgba=float[4] in [0..1], h in [0..359], s and l in [0..1], a in [0..1]
inline bool hsla2rgba(float *rgba, const float h, const float s, const float l, const float a) {
    const float C = (1 - fabsf(2 * l - 1)) * s;
    const float X = C * (1 - fabsf(fmodf(h / 60.f, 2) - 1));
    const float m = l - C / 2.f;

    if (h >= 0 && h < 60) {
        rgba[0] = C;
        rgba[1] = X;
        rgba[2] = 0.f;
    } else if (h >= 60 && h < 120) {
        rgba[0] = X;
        rgba[1] = C;
        rgba[2] = 0.f;
    } else if (h >= 120 && h < 180) {
        rgba[0] = 0.f;
        rgba[1] = C;
        rgba[2] = X;
    } else if (h >= 180 && h < 240) {
        rgba[0] = 0.f;
        rgba[1] = X;
        rgba[2] = C;
    } else if (h >= 240 && h < 300) {
        rgba[0] = X;
        rgba[1] = 0.f;
        rgba[2] = C;
    } else if (h >= 300 && h < 360) {
        rgba[0] = C;
        rgba[1] = 0.f;
        rgba[2] = X;
    }

    rgba[0] = rgba[0] + m;
    rgba[1] = rgba[1] + m;
    rgba[2] = rgba[2] + m;
    rgba[3] = a;

    return true;
}

}  // namespace ara
