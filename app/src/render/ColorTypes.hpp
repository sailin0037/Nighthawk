#pragma once

#if defined(_WIN32)
#include <d2d1_1.h>
#endif

namespace Nighthawk {

#if defined(_WIN32)
using RgbaColor = D2D1_COLOR_F;
#else
struct RgbaColor {
    float r;
    float g;
    float b;
    float a;
};
#endif

} // namespace Nighthawk
