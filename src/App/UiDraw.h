// MeetRec - small GDI+ drawing toolkit for the custom Win32 UI.
//
// The product UI is drawn by hand (no WebView, no XAML): rounded cards,
// toggles, menus and icons share this theme and these helpers so every window
// looks like one product. All measurements are logical pixels; callers scale
// them with the window DPI.
#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <string>

#include "Localization.h"

namespace vsr::app::ui {

// --- Theme ---------------------------------------------------------------
//
// Every window is hand-drawn, so the theme is a single palette swap: the
// color accessors below read the active palette instead of hardcoded values,
// which keeps ~300 call sites theme-agnostic. "System" follows the Windows
// app light/dark preference and re-resolves on WM_SETTINGCHANGE.
enum class ThemeMode { System, Light, Dark };

struct Palette {
    Gdiplus::Color window;
    Gdiplus::Color surface;
    Gdiplus::Color surfaceMuted;
    Gdiplus::Color titleBar;
    Gdiplus::Color border;
    Gdiplus::Color borderStrong;
    Gdiplus::Color divider;
    Gdiplus::Color text;
    Gdiplus::Color textSecondary;
    Gdiplus::Color textTertiary;
    Gdiplus::Color primary;
    Gdiplus::Color primaryHover;
    Gdiplus::Color primaryPressed;
    Gdiplus::Color primaryDisabled;
    Gdiplus::Color onPrimaryDisabled;
    Gdiplus::Color primarySoft;
    Gdiplus::Color primarySoftBorder;
    Gdiplus::Color infoSoft;
    Gdiplus::Color infoBorder;
    Gdiplus::Color infoText;
    Gdiplus::Color success;
    Gdiplus::Color successSoft;
    Gdiplus::Color danger;
    Gdiplus::Color dangerHover;
    Gdiplus::Color dangerPressed;
    Gdiplus::Color dangerDisabled;
    Gdiplus::Color dangerSoft;
    Gdiplus::Color dangerBorder;
    Gdiplus::Color dangerText;
    Gdiplus::Color warning;
    Gdiplus::Color warningSoft;
    Gdiplus::Color warningText;
    Gdiplus::Color toggleOff;
    Gdiplus::Color toggleOnDisabled;
    Gdiplus::Color checkDisabledFill;
    Gdiplus::Color checkDisabledGlyph;
    Gdiplus::Color controlBg;
    Gdiplus::Color controlHover;
    Gdiplus::Color hoverTint;
    Gdiplus::Color pressedTint;
    Gdiplus::Color overlay;
    // Backdrop behind video frames (preview placeholder, result thumbnail);
    // darker than the window in both themes so it reads as an inset.
    Gdiplus::Color mediaBg;
    Gdiplus::Color levelOn;
    Gdiplus::Color levelOff;
};

namespace theme {
// Reads HKCU ...\Themes\Personalize\AppsUseLightTheme; defaults to light when
// the value is missing (Windows 10 pre-1903, fresh profiles).
bool SystemPrefersDark();
// Stores the mode and resolves the active palette.
void Apply(ThemeMode mode);
// Re-resolves the palette when the mode is "system" (WM_SETTINGCHANGE).
// Returns true when the effective dark state changed.
bool RefreshFromSystem();
ThemeMode Mode();
bool IsDark();
// Mode string used by settings.json: "system" / "light" / "dark".
ThemeMode ModeFromString(const std::string& value);
const char* ModeToString(ThemeMode mode);
} // namespace theme

// The palette the color accessors below read.
const Palette& CurrentPalette();

namespace colors {
inline Gdiplus::Color Window() { return CurrentPalette().window; }
inline Gdiplus::Color Surface() { return CurrentPalette().surface; }
inline Gdiplus::Color SurfaceMuted() { return CurrentPalette().surfaceMuted; }
inline Gdiplus::Color TitleBar() { return CurrentPalette().titleBar; }
inline Gdiplus::Color Border() { return CurrentPalette().border; }
inline Gdiplus::Color BorderStrong() { return CurrentPalette().borderStrong; }
inline Gdiplus::Color Divider() { return CurrentPalette().divider; }
inline Gdiplus::Color Text() { return CurrentPalette().text; }
inline Gdiplus::Color TextSecondary() { return CurrentPalette().textSecondary; }
inline Gdiplus::Color TextTertiary() { return CurrentPalette().textTertiary; }
inline Gdiplus::Color Primary() { return CurrentPalette().primary; }
inline Gdiplus::Color PrimaryHover() { return CurrentPalette().primaryHover; }
inline Gdiplus::Color PrimaryPressed() { return CurrentPalette().primaryPressed; }
inline Gdiplus::Color PrimaryDisabled() { return CurrentPalette().primaryDisabled; }
inline Gdiplus::Color OnPrimaryDisabled() { return CurrentPalette().onPrimaryDisabled; }
inline Gdiplus::Color PrimarySoft() { return CurrentPalette().primarySoft; }
inline Gdiplus::Color PrimarySoftBorder() { return CurrentPalette().primarySoftBorder; }
inline Gdiplus::Color InfoSoft() { return CurrentPalette().infoSoft; }
inline Gdiplus::Color InfoBorder() { return CurrentPalette().infoBorder; }
inline Gdiplus::Color InfoText() { return CurrentPalette().infoText; }
inline Gdiplus::Color Success() { return CurrentPalette().success; }
inline Gdiplus::Color SuccessSoft() { return CurrentPalette().successSoft; }
inline Gdiplus::Color Danger() { return CurrentPalette().danger; }
inline Gdiplus::Color DangerHover() { return CurrentPalette().dangerHover; }
inline Gdiplus::Color DangerPressed() { return CurrentPalette().dangerPressed; }
inline Gdiplus::Color DangerDisabled() { return CurrentPalette().dangerDisabled; }
inline Gdiplus::Color DangerSoft() { return CurrentPalette().dangerSoft; }
inline Gdiplus::Color DangerBorder() { return CurrentPalette().dangerBorder; }
inline Gdiplus::Color DangerText() { return CurrentPalette().dangerText; }
inline Gdiplus::Color Warning() { return CurrentPalette().warning; }
inline Gdiplus::Color WarningSoft() { return CurrentPalette().warningSoft; }
// Readable amber for warning text on the current surface (Warning() is too
// bright to pass contrast checks as a foreground color).
inline Gdiplus::Color WarningText() { return CurrentPalette().warningText; }
inline Gdiplus::Color ToggleOff() { return CurrentPalette().toggleOff; }
inline Gdiplus::Color ToggleOnDisabled() { return CurrentPalette().toggleOnDisabled; }
inline Gdiplus::Color CheckDisabledFill() { return CurrentPalette().checkDisabledFill; }
inline Gdiplus::Color CheckDisabledGlyph() { return CurrentPalette().checkDisabledGlyph; }
inline Gdiplus::Color ControlBg() { return CurrentPalette().controlBg; }
inline Gdiplus::Color ControlHover() { return CurrentPalette().controlHover; }
inline Gdiplus::Color HoverTint() { return CurrentPalette().hoverTint; }
inline Gdiplus::Color PressedTint() { return CurrentPalette().pressedTint; }
// Foreground colors that must not follow the theme.
inline Gdiplus::Color White() { return Gdiplus::Color(255, 255, 255, 255); }
inline Gdiplus::Color Black() { return Gdiplus::Color(255, 0, 0, 0); }
inline Gdiplus::Color Overlay() { return CurrentPalette().overlay; }
inline Gdiplus::Color MediaBg() { return CurrentPalette().mediaBg; }
inline Gdiplus::Color LevelOn() { return CurrentPalette().levelOn; }
inline Gdiplus::Color LevelOff() { return CurrentPalette().levelOff; }
} // namespace colors

int Scale(int logical, UINT dpi);
float ScaleF(float logical, UINT dpi);

// Tells DWM the window is dark so the system-drawn 1px frame (and any native
// popup it owns) matches the custom-drawn content. Safe on Windows 10, where
// the attribute is ignored.
void ApplyDarkTitleBar(HWND hwnd, bool dark);

bool HasCjk(const std::wstring& text);

enum class FontRole {
    Body,
    BodyStrong,
    Small,
    SmallStrong,
    Section,
    Title,
    Button,
    Big,
    Timer,
    Badge,
    Mono,
};

// Owns the fonts for one DPI/language combination. For() picks the CJK family
// for Chinese text (the product is bilingual even in the English UI, because
// window titles and device names often contain Chinese).
class Fonts {
public:
    Fonts() = default;
    ~Fonts() { Destroy(); }
    Fonts(const Fonts&) = delete;
    Fonts& operator=(const Fonts&) = delete;

    void Create(UINT dpi, i18n::Language language);
    void Destroy();
    Gdiplus::Font* For(FontRole role, const std::wstring& text) const;
    float Size(FontRole role) const;
    UINT Dpi() const noexcept { return dpi_; }

private:
    void CreateSet(const wchar_t* family, Gdiplus::Font** out);
    void DestroySet(Gdiplus::Font** set);

    UINT dpi_ = 96;
    i18n::Language language_ = i18n::Language::ZhCn;
    Gdiplus::Font* latin_[11] = {};
    Gdiplus::Font* cjk_[11] = {};
};

enum class Align { Near, Center, Far };
enum class VAlign { Near, Center, Far };

void FillRect(Gdiplus::Graphics& graphics, const Gdiplus::RectF& rect,
              const Gdiplus::Color& color);
void FillRoundRect(Gdiplus::Graphics& graphics, const Gdiplus::RectF& rect, float radius,
                   const Gdiplus::Color& color);
void StrokeRoundRect(Gdiplus::Graphics& graphics, const Gdiplus::RectF& rect, float radius,
                     const Gdiplus::Color& color, float width = 1.0f);
void FillRoundRectWithBorder(Gdiplus::Graphics& graphics, const Gdiplus::RectF& rect,
                             float radius, const Gdiplus::Color& fill,
                             const Gdiplus::Color& border, float borderWidth = 1.0f);
void DrawLine(Gdiplus::Graphics& graphics, float x1, float y1, float x2, float y2,
              const Gdiplus::Color& color, float width = 1.0f);
void DrawCircle(Gdiplus::Graphics& graphics, const Gdiplus::RectF& rect,
                const Gdiplus::Color& fill, const Gdiplus::Color& border,
                float borderWidth = 1.0f);

void DrawText(Gdiplus::Graphics& graphics, const Fonts& fonts, const std::wstring& text,
              const Gdiplus::RectF& rect, FontRole role, const Gdiplus::Color& color,
              Align align = Align::Near, VAlign valign = VAlign::Center, bool ellipsis = true);
void DrawTextWrapped(Gdiplus::Graphics& graphics, const Fonts& fonts, const std::wstring& text,
                     const Gdiplus::RectF& rect, FontRole role, const Gdiplus::Color& color,
                     Align align = Align::Near);
Gdiplus::SizeF MeasureText(Gdiplus::Graphics& graphics, const Fonts& fonts,
                           const std::wstring& text, FontRole role);

// Draws a clipped path of the given color; used for small vector icons.
enum class Icon {
    None,
    Logo,
    Gear,
    More,
    Minimize,
    Maximize,
    Restore,
    Close,
    ChevronDown,
    Folder,
    Video,
    Speaker,
    Microphone,
    MicrophoneMuted,
    Check,
    Alert,
    Play,
    Pause,
    Square,
    Record,
    File,
    Captions,
    Clock,
    Info,
    Search,
    Refresh,
    Help,
    Exit,
    Window,
    Sliders,
    Globe,
    External,
    Diagnostics,
};

void DrawIcon(Gdiplus::Graphics& graphics, Icon icon, const Gdiplus::RectF& rect,
              const Gdiplus::Color& color, float strokeWidth = 1.6f);

// Draws the product mark: rounded blue tile + white camera glyph.
void DrawLogo(Gdiplus::Graphics& graphics, const Gdiplus::RectF& rect, float radius);

enum class ButtonStyle { Primary, Secondary, Danger, Ghost };

// Shared controls so the main window, picker and settings stay consistent.
void DrawButton(Gdiplus::Graphics& graphics, const Fonts& fonts, const Gdiplus::RectF& rect,
                const std::wstring& label, ButtonStyle style, bool hover, bool pressed,
                bool enabled, Icon icon = Icon::None);
void DrawToggleSwitch(Gdiplus::Graphics& graphics, const Gdiplus::RectF& rect, bool on,
                      bool enabled, bool hover, UINT dpi);
void DrawCheckBox(Gdiplus::Graphics& graphics, const Gdiplus::RectF& box, bool checked,
                  bool enabled, bool hover, UINT dpi);
void DrawSectionHeader(Gdiplus::Graphics& graphics, const Fonts& fonts,
                       const Gdiplus::RectF& badge, int number, const std::wstring& title,
                       const Gdiplus::Color& badgeColor, const Gdiplus::Color& titleColor);
void DrawLevelMeter(Gdiplus::Graphics& graphics, const Gdiplus::RectF& rect, float level,
                    int segments, UINT dpi);

// A compact path for narrow controls: "C:\...\Videos\Recordings".
std::wstring CompactPath(const std::wstring& path, size_t maxChars);

// Initials used when a target window has no icon ("Teams" -> "T").
std::wstring InitialFor(const std::wstring& name);

} // namespace vsr::app::ui
