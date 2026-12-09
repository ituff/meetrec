// Virtual Screen Recorder - pure screen geometry helpers.
//
// Window recording is in place, so the product never moves the target window;
// the only consumer is the internal QA window (`--dev-record-window`), which
// parks itself in a corner of the work area so the recorded content is real.
#pragma once

#include <windows.h>

namespace vsr::window {

// Tucks `windowRect` into the bottom-right corner of `workArea` (size
// preserved and clamped into the work area, wholly inside). Used for remote
// (RDP) sessions and the QA test window, where DWM may not compose fully
// off-screen windows. Unit-testable without a display stack.
RECT ComputeOnScreenCornerRect(const RECT& windowRect, const RECT& workArea);

} // namespace vsr::window
