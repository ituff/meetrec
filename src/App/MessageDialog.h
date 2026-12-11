// MeetRec - themed modal dialogs.
//
// The product UI is hand-drawn from a palette, but MessageBoxW is painted by
// Windows and stays light in dark mode. This module keeps MessageBoxW's call
// contract (MB_OK / MB_OKCANCEL / MB_YESNO + MB_ICON* + MB_DEFBUTTON1|2 and the
// IDOK / IDCANCEL / IDYES / IDNO return values) so call sites only swap the
// function name, while the dialog itself follows the active theme.
#pragma once

#include <windows.h>

#include <string>

namespace vsr::app::ui::dialog {

// Shows a modal dialog owned by `owner` and returns IDOK / IDCANCEL / IDYES /
// IDNO. Falls back to the system MessageBoxW if the custom window cannot be
// created, so a caller never loses its answer.
int Show(HWND owner, const std::wstring& text, const std::wstring& caption, UINT type);

} // namespace vsr::app::ui::dialog
