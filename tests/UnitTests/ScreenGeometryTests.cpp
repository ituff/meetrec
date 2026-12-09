// Screen geometry tests: the QA test window's corner placement.
#include "TestFramework.h"
#include <WindowManagement/ScreenGeometry.h>

using vsr::window::ComputeOnScreenCornerRect;

namespace {

RECT Rect(long l, long t, long r, long b) {
    RECT rect{};
    rect.left = l;
    rect.top = t;
    rect.right = r;
    rect.bottom = b;
    return rect;
}

} // namespace

VSR_TEST(ScreenGeometry, TucksIntoBottomRightCorner) {
    const RECT park = ComputeOnScreenCornerRect(Rect(0, 0, 800, 600), Rect(0, 0, 1920, 1040));
    VSR_CHECK_EQ(park.left, 1112L);  // 1920 - 8 - 800
    VSR_CHECK_EQ(park.top, 432L);    // 1040 - 8 - 600
    VSR_CHECK_EQ(park.right, 1912L);
    VSR_CHECK_EQ(park.bottom, 1032L);
}

VSR_TEST(ScreenGeometry, ClampsOversizedWindowIntoWorkArea) {
    const RECT park = ComputeOnScreenCornerRect(Rect(0, 0, 4000, 2000), Rect(0, 0, 1920, 1040));
    VSR_CHECK_EQ(park.left, 0L);
    VSR_CHECK_EQ(park.top, 0L);
    VSR_CHECK_EQ(park.right, 1920L);
    VSR_CHECK_EQ(park.bottom, 1040L);
}

VSR_TEST(ScreenGeometry, RespectsWorkAreaOffset) {
    const RECT park = ComputeOnScreenCornerRect(Rect(0, 0, 800, 600), Rect(1920, 0, 3840, 1040));
    VSR_CHECK_EQ(park.left, 3032L);  // 3840 - 8 - 800
    VSR_CHECK_EQ(park.top, 432L);
    VSR_CHECK_EQ(park.right, 3832L);
    VSR_CHECK_EQ(park.bottom, 1032L);
}

VSR_TEST(ScreenGeometry, DegenerateWorkAreaPinsToOrigin) {
    const RECT park = ComputeOnScreenCornerRect(Rect(0, 0, 800, 600), Rect(0, 0, 0, 0));
    VSR_CHECK_EQ(park.left, 0L);
    VSR_CHECK_EQ(park.top, 0L);
    VSR_CHECK_EQ(park.right, 800L);
    VSR_CHECK_EQ(park.bottom, 600L);
}
