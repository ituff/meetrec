#include "MessageDialog.h"

#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <string>

#include "Localization.h"
#include "UiDraw.h"

#pragma comment(lib, "dwmapi.lib")

namespace vsr::app::ui::dialog {

namespace {

constexpr wchar_t kDialogClassName[] = L"VsrMessageDialog";

enum class Kind { Info, Warning, Error, Question };

Kind KindFromFlags(UINT type) {
    switch (type & MB_ICONMASK) {
        case MB_ICONWARNING: return Kind::Warning;
        case MB_ICONERROR: return Kind::Error;
        case MB_ICONQUESTION: return Kind::Question;
        default: return Kind::Info;
    }
}

Gdiplus::Color AccentFor(Kind kind) {
    switch (kind) {
        case Kind::Warning: return colors::Warning();
        case Kind::Error: return colors::Danger();
        case Kind::Question: return colors::Primary();
        case Kind::Info: break;
    }
    return colors::Primary();
}

Icon IconFor(Kind kind) {
    switch (kind) {
        case Kind::Warning: return Icon::Alert;
        case Kind::Error: return Icon::Alert;
        case Kind::Question: return Icon::Help;
        case Kind::Info: break;
    }
    return Icon::Info;
}

class MessageDialog {
public:
    MessageDialog(HWND owner, std::wstring text, std::wstring caption, UINT type)
        : owner_(owner),
          text_(std::move(text)),
          caption_(std::move(caption)),
          type_(type),
          kind_(KindFromFlags(type)),
          hasCancelButton_((type & MB_TYPEMASK) != MB_OK),
          yesNo_((type & MB_TYPEMASK) == MB_YESNO),
          defaultIsPrimary_((type & MB_DEFMASK) != MB_DEFBUTTON2) {}

    ~MessageDialog() {
        ReleaseBackBuffer();
        if (hwnd_ != nullptr) {
            DestroyWindow(hwnd_);
            hwnd_ = nullptr;
        }
        fonts_.Destroy();
    }

    MessageDialog(const MessageDialog&) = delete;
    MessageDialog& operator=(const MessageDialog&) = delete;

    // Returns IDOK/IDCANCEL/IDYES/IDNO, or -1 when the window could not be
    // created (the caller then falls back to MessageBoxW).
    int Run();

private:
    bool Create();
    void Layout();
    void Paint(HDC target);
    void Finish(int result);
    void ReleaseBackBuffer();

    static LRESULT CALLBACK Thunk(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT Handle(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    std::wstring PrimaryLabel() const {
        return i18n::Text(yesNo_ ? i18n::Str::DialogYes : i18n::Str::DialogOk);
    }
    std::wstring SecondaryLabel() const {
        return i18n::Text(yesNo_ ? i18n::Str::DialogNo : i18n::Str::DialogCancel);
    }
    int PrimaryResult() const { return yesNo_ ? IDYES : IDOK; }
    int SecondaryResult() const { return yesNo_ ? IDNO : IDCANCEL; }
    // Esc always means "leave things as they are".
    int DismissResult() const { return hasCancelButton_ ? SecondaryResult() : IDOK; }

    HWND owner_ = nullptr;
    HWND hwnd_ = nullptr;
    UINT dpi_ = 96;
    std::wstring text_;
    std::wstring caption_;
    UINT type_ = MB_OK;
    Kind kind_ = Kind::Info;
    bool hasCancelButton_ = false;
    bool yesNo_ = false;
    bool defaultIsPrimary_ = true;

    ui::Fonts fonts_;
    Gdiplus::RectF primaryRect_;
    Gdiplus::RectF secondaryRect_;
    Gdiplus::RectF closeRect_;
    int hover_ = 0;   // 0 none, 1 primary, 2 secondary, 3 close
    int pressed_ = 0;
    bool tracking_ = false;
    bool done_ = false;
    int result_ = IDOK;

    HDC memDc_ = nullptr;
    HBITMAP memBmp_ = nullptr;
    int memWidth_ = 0;
    int memHeight_ = 0;
};

bool MessageDialog::Create() {
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &MessageDialog::Thunk;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kDialogClassName;
    RegisterClassExW(&wc);

    dpi_ = owner_ != nullptr ? GetDpiForWindow(owner_) : GetDpiForSystem();
    if (dpi_ == 0) dpi_ = 96;
    fonts_.Create(dpi_, i18n::CurrentLanguage());

    const auto S = [this](float value) { return ScaleF(value, dpi_); };
    const float width = S(460.0f);
    const float textWidth = width - S(44.0f);

    // Measure the wrapped body so the dialog is exactly as tall as it needs.
    float bodyHeight = S(20.0f);
    {
        HDC screen = GetDC(nullptr);
        if (screen != nullptr) {
            Gdiplus::Graphics graphics(screen);
            graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
            Gdiplus::Font* font = fonts_.For(FontRole::Body, text_);
            Gdiplus::StringFormat format;
            format.SetHotkeyPrefix(Gdiplus::HotkeyPrefixNone);
            Gdiplus::RectF bounds;
            graphics.MeasureString(text_.c_str(), static_cast<INT>(text_.size()), font,
                                   Gdiplus::RectF(0, 0, textWidth, S(2000.0f)), &format,
                                   &bounds);
            bodyHeight = std::max(S(20.0f), bounds.Height);
            ReleaseDC(nullptr, screen);
        }
    }

    const float buttonHeight = S(34.0f);
    const float height = S(22.0f) + S(26.0f) + S(12.0f) + bodyHeight + S(20.0f) +
                         buttonHeight + S(20.0f);

    hwnd_ = CreateWindowExW(WS_EX_DLGMODALFRAME, kDialogClassName, caption_.c_str(),
                            WS_POPUP | WS_CLIPCHILDREN, 0, 0, static_cast<int>(width),
                            static_cast<int>(height), owner_, nullptr, instance, this);
    if (hwnd_ == nullptr) return false;
    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

    DWORD corner = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    ui::ApplyDarkTitleBar(hwnd_, ui::theme::IsDark());

    Layout();

    // Center on the owner, or on the work area when there is none.
    RECT anchor = {};
    if (owner_ != nullptr && GetWindowRect(owner_, &anchor)) {
        // use owner rect
    } else {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &anchor, 0);
    }
    const int w = static_cast<int>(width);
    const int h = static_cast<int>(height);
    const int x = anchor.left + ((anchor.right - anchor.left) - w) / 2;
    const int y = anchor.top + ((anchor.bottom - anchor.top) - h) / 2;
    SetWindowPos(hwnd_, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    return true;
}

void MessageDialog::Layout() {
    RECT rc = {};
    GetClientRect(hwnd_, &rc);
    const float width = static_cast<float>(rc.right - rc.left);
    const float height = static_cast<float>(rc.bottom - rc.top);
    const auto S = [this](float value) { return ScaleF(value, dpi_); };

    closeRect_ = Gdiplus::RectF(width - S(36.0f), S(14.0f), S(22.0f), S(22.0f));

    const float buttonHeight = S(34.0f);
    const float buttonY = height - S(20.0f) - buttonHeight;
    const float primaryWidth = S(yesNo_ ? 76.0f : 84.0f);
    const float secondaryWidth = S(yesNo_ ? 76.0f : 84.0f);
    primaryRect_ = Gdiplus::RectF(width - S(22.0f) - primaryWidth, buttonY, primaryWidth,
                                  buttonHeight);
    if (hasCancelButton_) {
        secondaryRect_ = Gdiplus::RectF(primaryRect_.X - S(10.0f) - secondaryWidth, buttonY,
                                        secondaryWidth, buttonHeight);
    } else {
        secondaryRect_ = Gdiplus::RectF();
    }
}

void MessageDialog::ReleaseBackBuffer() {
    if (memDc_ != nullptr) {
        DeleteDC(memDc_);
        memDc_ = nullptr;
    }
    if (memBmp_ != nullptr) {
        DeleteObject(memBmp_);
        memBmp_ = nullptr;
    }
    memWidth_ = 0;
    memHeight_ = 0;
}

void MessageDialog::Paint(HDC target) {
    RECT rc = {};
    GetClientRect(hwnd_, &rc);
    const int width = rc.right - rc.left;
    const int height = rc.bottom - rc.top;
    if (width <= 0 || height <= 0) return;

    if (memDc_ == nullptr || memWidth_ != width || memHeight_ != height) {
        ReleaseBackBuffer();
        HDC screen = GetDC(hwnd_);
        memDc_ = CreateCompatibleDC(screen);
        memBmp_ = CreateCompatibleBitmap(screen, width, height);
        ReleaseDC(hwnd_, screen);
        if (memDc_ == nullptr || memBmp_ == nullptr) return;
        SelectObject(memDc_, memBmp_);
        memWidth_ = width;
        memHeight_ = height;
    }

    {
        Gdiplus::Graphics graphics(memDc_);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        const auto S = [this](float value) { return ScaleF(value, dpi_); };
        const float w = static_cast<float>(width);
        const float h = static_cast<float>(height);

        ui::FillRect(graphics, Gdiplus::RectF(0, 0, w, h), colors::Surface());

        // Heading: severity icon + title, with a close button on the right.
        const float iconSize = S(18.0f);
        const Gdiplus::RectF iconRect(S(22.0f), S(22.0f) + S(2.0f), iconSize, iconSize);
        ui::DrawIcon(graphics, IconFor(kind_), iconRect, AccentFor(kind_), S(1.7f));
        ui::DrawText(graphics, fonts_, caption_,
                     Gdiplus::RectF(S(50.0f), S(20.0f), w - S(94.0f), S(26.0f)),
                     FontRole::BodyStrong, colors::Text(), Align::Near, VAlign::Center,
                     true);
        if (hover_ == 3) {
            ui::FillRoundRect(graphics, closeRect_, S(5.0f), colors::HoverTint());
        }
        ui::DrawIcon(graphics, Icon::Close,
                     Gdiplus::RectF(closeRect_.X + S(5.0f), closeRect_.Y + S(5.0f),
                                    S(12.0f), S(12.0f)),
                     colors::TextSecondary(), S(1.2f));

        ui::DrawTextWrapped(graphics, fonts_, text_,
                            Gdiplus::RectF(S(22.0f), S(22.0f) + S(26.0f) + S(12.0f),
                                           w - S(44.0f), h - S(120.0f)),
                            FontRole::Body, colors::TextSecondary(), Align::Near);

        if (hasCancelButton_) {
            ui::DrawButton(graphics, fonts_, secondaryRect_, SecondaryLabel(),
                           ButtonStyle::Secondary, hover_ == 2, pressed_ == 2, true);
        }
        ui::DrawButton(graphics, fonts_, primaryRect_, PrimaryLabel(), ButtonStyle::Primary,
                       hover_ == 1, pressed_ == 1, true);
    }

    HDC dc = target != nullptr ? target : GetDC(hwnd_);
    BitBlt(dc, 0, 0, width, height, memDc_, 0, 0, SRCCOPY);
    if (target == nullptr) ReleaseDC(hwnd_, dc);
}

void MessageDialog::Finish(int result) {
    if (done_) return;
    done_ = true;
    result_ = result;
    ShowWindow(hwnd_, SW_HIDE);
}

int MessageDialog::Run() {
    if (!Create()) return -1;
    if (owner_ != nullptr) EnableWindow(owner_, FALSE);
    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
    SetForegroundWindow(hwnd_);
    SetFocus(hwnd_);

    MSG msg = {};
    while (!done_ && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (!done_ && msg.message == WM_QUIT) {
        // The app is shutting down: hand the quit back to the outer loop.
        PostQuitMessage(static_cast<int>(msg.wParam));
    }
    if (owner_ != nullptr && IsWindow(owner_)) {
        EnableWindow(owner_, TRUE);
        SetActiveWindow(owner_);
    }
    return result_;
}

LRESULT CALLBACK MessageDialog::Thunk(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<MessageDialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self != nullptr ? self->Handle(hwnd, msg, wp, lp)
                           : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT MessageDialog::Handle(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps = {};
            HDC dc = BeginPaint(hwnd, &ps);
            Paint(dc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            Paint(reinterpret_cast<HDC>(wp));
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
            Layout();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_SETTINGCHANGE:
            ui::theme::RefreshFromSystem();
            ui::ApplyDarkTitleBar(hwnd, ui::theme::IsDark());
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) {
                Finish(DismissResult());
                return 0;
            }
            if (wp == VK_RETURN) {
                Finish(defaultIsPrimary_ ? PrimaryResult() : SecondaryResult());
                return 0;
            }
            if (wp == VK_TAB && hasCancelButton_) {
                defaultIsPrimary_ = !defaultIsPrimary_;
                return 0;
            }
            break;
        case WM_CLOSE:
            Finish(DismissResult());
            return 0;
        case WM_MOUSEMOVE: {
            if (!tracking_) {
                TRACKMOUSEEVENT track = {};
                track.cbSize = sizeof(track);
                track.dwFlags = TME_LEAVE;
                track.hwndTrack = hwnd;
                TrackMouseEvent(&track);
                tracking_ = true;
            }
            const POINT point = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            int hover = 0;
            const auto inside = [&point](const Gdiplus::RectF& rect) {
                return rect.Width > 0.0f && point.x >= rect.X &&
                       point.x < rect.GetRight() && point.y >= rect.Y &&
                       point.y < rect.GetBottom();
            };
            if (inside(primaryRect_)) hover = 1;
            else if (inside(secondaryRect_)) hover = 2;
            else if (inside(closeRect_)) hover = 3;
            if (hover != hover_) {
                hover_ = hover;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetCursor(LoadCursorW(nullptr, hover != 0 ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_MOUSELEAVE:
            tracking_ = false;
            if (hover_ != 0) {
                hover_ = 0;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            const POINT point = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            pressed_ = 0;
            if (point.x >= primaryRect_.X && point.x < primaryRect_.GetRight() &&
                point.y >= primaryRect_.Y && point.y < primaryRect_.GetBottom()) {
                pressed_ = 1;
            } else if (secondaryRect_.Width > 0.0f && point.x >= secondaryRect_.X &&
                       point.x < secondaryRect_.GetRight() && point.y >= secondaryRect_.Y &&
                       point.y < secondaryRect_.GetBottom()) {
                pressed_ = 2;
            }
            if (pressed_ != 0) InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONUP: {
            const POINT point = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            const int wasPressed = pressed_;
            pressed_ = 0;
            if (wasPressed == 1 && point.x >= primaryRect_.X &&
                point.x < primaryRect_.GetRight() && point.y >= primaryRect_.Y &&
                point.y < primaryRect_.GetBottom()) {
                Finish(PrimaryResult());
                return 0;
            }
            if (wasPressed == 2 && point.x >= secondaryRect_.X &&
                point.x < secondaryRect_.GetRight() && point.y >= secondaryRect_.Y &&
                point.y < secondaryRect_.GetBottom()) {
                Finish(SecondaryResult());
                return 0;
            }
            if (point.x >= closeRect_.X && point.x < closeRect_.GetRight() &&
                point.y >= closeRect_.Y && point.y < closeRect_.GetBottom()) {
                Finish(DismissResult());
                return 0;
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) {
                hover_ = 0;
                pressed_ = 0;
            }
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int Show(HWND owner, const std::wstring& text, const std::wstring& caption, UINT type) {
    MessageDialog dialog(owner, text, caption, type);
    const int result = dialog.Run();
    if (result < 0) {
        // Never leave the caller without an answer if the window cannot be
        // created (for example while the process is shutting down).
        return MessageBoxW(owner, text.c_str(), caption.c_str(), type);
    }
    return result;
}

} // namespace vsr::app::ui::dialog
