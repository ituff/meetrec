#include "ScreenGeometry.h"

namespace vsr::window {

RECT ComputeOnScreenCornerRect(const RECT& windowRect, const RECT& workArea) {
    const long winW = windowRect.right - windowRect.left;
    const long winH = windowRect.bottom - windowRect.top;

    // Clamp into the work area, then tuck into the bottom-right corner.
    long w = winW;
    long h = winH;
    const long areaW = workArea.right - workArea.left;
    const long areaH = workArea.bottom - workArea.top;
    if (areaW > 0 && w > areaW) w = areaW;
    if (areaH > 0 && h > areaH) h = areaH;

    long x = workArea.right - 8 - w;
    long y = workArea.bottom - 8 - h;
    // A window that fills (or overflows) the work area would otherwise start
    // at a negative offset; pin it to the work-area origin instead.
    if (x < workArea.left) x = workArea.left;
    if (y < workArea.top) y = workArea.top;

    RECT out = windowRect;
    out.left = x;
    out.top = y;
    out.right = x + w;
    out.bottom = y + h;
    return out;
}

} // namespace vsr::window
