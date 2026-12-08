//
// Created by user on 30.03.2022.
//

#pragma once

#include <Property.h>

namespace ara {

class GLSLChromaKeyPar {
public:
    Property<bool>        freeze      = false;
    Property<bool>        chromaKey   = true;
    Property<bool>        removeSpill = false;
    Property<bool>        showMask    = false;
    Property<bool>        showHue     = false;
    Property<bool>        showSat     = false;
    Property<bool>        procHisto   = true;
    Property<bool>        backImg     = false;
    Property<std::string> ndiInIP;
    Property<int>         width       = 3840;
    Property<int>         height      = 2160;
    Property<int>         ndiColorFmt{0, 0, 100, 1};
    Property<float>       blurIt{1.f, 1.f, 10.f, 1.f};

    Property<bool> actMask1 = true;
    Property<bool> actMask2 = true;

    Property<float> keyCol_r{0.f, 0.f, 255.f, 1.f};
    Property<float> keyCol_g{255.f, 0.f, 255.f, 1.f};
    Property<float> keyCol_b{0.f, 0.f, 255.f, 1.f};

    Property<float> keyCol2_r{65.f, 0.f, 255.f, 1.f};
    Property<float> keyCol2_g{117.f, 0.f, 255.f, 1.f};
    Property<float> keyCol2_b{43.f, 0.f, 255.f, 1.f};

    Property<float> range_x{0.054f, 0.f, 1.f, 0.001f};
    Property<float> range_y{0.159f, 0.f, 0.5f, 0.001f};

    Property<float> range2_x{0.054f, 0.f, 1.f, 0.001f};
    Property<float> range2_y{0.25f, 0.f, 0.5f, 0.001f};

    Property<float> spillRange_x{0.12f, 0.f, 1.f, 0.01f};
    Property<float> spillRange_y{0.29f, 0.f, 1.f, 0.01f};

    Property<float> maskGamma{0.87f, 0.f, 2.f, 0.01f};
    Property<float> maskGamma2{0.64f, 0.f, 2.f, 0.01f};
    Property<float> maskBlurSize{1.f, 0.f, 1.5f, 0.01f};
    Property<float> satu{1.18f, 0.f, 2.f, 0.01f};

    Property<float> maskCut_x{0.16f, 0.f, 1.f, 0.01f};
    Property<float> maskCut_y{1.f, 0.f, 1.f, 0.01f};
};

}  // namespace ara
