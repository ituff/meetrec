#include "SettingsWindow.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "winmm.lib")

#include <algorithm>
#include <filesystem>
#include <thread>
#include <vector>

#include <Application/AiClient.h>
#include <Application/AiConfig.h>
#include <Application/Diagnostics.h>
#include <Application/LocalTts.h>
#include <Infrastructure/Log.h>
#include <Infrastructure/Paths.h>
#include <Infrastructure/Strings.h>
#include <Speech/SpeechModelPack.h>

#include "AppMenu.h"
#include "Application.h"
#include "MessageDialog.h"
#include "ModelDownloadWindow.h"
#include "Version.h"

#if __has_include("VersionGenerated.h")
#include "VersionGenerated.h"
#endif

namespace vsr::app {

namespace {

constexpr wchar_t kSettingsClassName[] = L"VsrSettingsWindow";
constexpr UINT WM_APP_SETTINGS_BROWSE = WM_APP + 7;
constexpr UINT WM_APP_SETTINGS_MODELS = WM_APP + 8;
constexpr UINT WM_APP_SETTINGS_TTS = WM_APP + 9;
constexpr int kPathEditId = 1001;
constexpr int kEndpointEditId = 1002;
constexpr int kApiKeyEditId = 1003;
constexpr int kAppIconResource = 1;
constexpr wchar_t kAuthorSiteUrl[] = L"https://www.msone.top";
constexpr wchar_t kAuthorGithubUrl[] = L"https://github.com/ituff";

constexpr UINT kCmdLanguageBase = 3000;
constexpr UINT kCmdQualityBase = 3010;
constexpr UINT kCmdEncoderBase = 3020;
constexpr UINT kCmdOutputDeviceBase = 3030;
constexpr UINT kCmdInputDeviceBase = 3040;
constexpr UINT kCmdCaptionFontBase = 3050;
constexpr UINT kCmdCaptionSizeBase = 3060;
constexpr UINT kCmdCaptionColorBase = 3070;
constexpr UINT kCmdCaptionPositionBase = 3080;
constexpr UINT kCmdTranslationLanguageBase = 3090;
constexpr UINT kCmdThemeBase = 3100;
constexpr UINT kCmdAiProviderBase = 3110;
constexpr UINT kCmdAiModelBase = 3200;

bool InRect(const RECT& rect, POINT point) {
    return point.x >= rect.left && point.x < rect.right && point.y >= rect.top &&
           point.y < rect.bottom;
}

} // namespace

SettingsWindow::SettingsWindow(HWND owner, std::function<void()> onChanged)
    : owner_(owner), onChanged_(std::move(onChanged)) {}

SettingsWindow::~SettingsWindow() {
    modelDownload_.reset();
    if (hwnd_ != nullptr) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (editFont_ != nullptr) DeleteObject(editFont_);
    if (editBrush_ != nullptr) DeleteObject(editBrush_);
    if (memDc_ != nullptr) DeleteDC(memDc_);
    if (memBmp_ != nullptr) DeleteObject(memBmp_);
    fonts_.Destroy();
}

std::wstring SettingsWindow::DefaultOutputDirectory() {
    std::filesystem::path videos;
    PWSTR raw = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Videos, 0, nullptr, &raw)) && raw != nullptr) {
        videos = raw;
        CoTaskMemFree(raw);
    } else {
        wchar_t profile[MAX_PATH] = {};
        if (GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH) > 0) {
            videos = std::filesystem::path(profile) / L"Videos";
        } else {
            videos = std::filesystem::path(L"C:\\");
        }
    }
    videos /= L"MeetRec";
    std::error_code ec;
    std::filesystem::create_directories(videos, ec);
    return videos.wstring();
}

void SettingsWindow::Show(Page page) {
    if (hwnd_ != nullptr) {
        ShowPage(page);
        ShowWindow(hwnd_, SW_SHOWNORMAL);
        SetForegroundWindow(hwnd_);
        return;
    }
    page_ = page;
    CreateWindowIfNeeded();
    if (hwnd_ == nullptr) return;
    EnableWindow(owner_, FALSE);
    ShowPage(page);
    ShowWindow(hwnd_, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd_);
    SetFocus(hwnd_);
}

void SettingsWindow::CreateWindowIfNeeded() {
    if (hwnd_ != nullptr) return;
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &SettingsWindow::WndProcThunk;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kSettingsClassName;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(kAppIconResource));
    RegisterClassExW(&wc);

    dpi_ = owner_ != nullptr ? GetDpiForWindow(owner_) : GetDpiForSystem();
    if (dpi_ == 0) dpi_ = 96;
    LoadSettings();
    fonts_.Create(dpi_, i18n::CurrentLanguage());
    editFont_ = CreateFontW(-ui::Scale(13, dpi_), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                            i18n::CurrentLanguage() == i18n::Language::ZhCn
                                ? L"Microsoft YaHei UI"
                                : L"Segoe UI");

    MONITORINFO info = {};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(MonitorFromWindow(owner_, MONITOR_DEFAULTTONEAREST), &info);
    const int workWidth = info.rcWork.right - info.rcWork.left;
    const int workHeight = info.rcWork.bottom - info.rcWork.top;
    const int width = std::min(ui::Scale(680, dpi_), workWidth - ui::Scale(32, dpi_));
    const int height = std::min(ui::Scale(620, dpi_), workHeight - ui::Scale(32, dpi_));
    const int x = info.rcWork.left + (workWidth - width) / 2;
    const int y = info.rcWork.top + (workHeight - height) / 2;
    const std::wstring title = std::wstring(i18n::Text(i18n::Str::AppName)) + L" - " +
                               i18n::Text(i18n::Str::SettingsTitle);
    hwnd_ = CreateWindowExW(WS_EX_TOOLWINDOW, kSettingsClassName, title.c_str(),
                            WS_POPUP | WS_CLIPCHILDREN, x, y, width, height, owner_,
                            nullptr, instance, this);
    if (hwnd_ == nullptr) {
        log::Error("UI", "SETTINGS_WINDOW_FAILED", L"",
                   L"CreateWindowExW failed for the settings window.",
                   {{"error", std::to_string(GetLastError())}});
        return;
    }
    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    DWORD corner = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    ui::ApplyDarkTitleBar(hwnd_, ui::theme::IsDark());

    pathEdit_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 0, 0,
                                hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kPathEditId)), instance,
                                nullptr);
    if (pathEdit_ != nullptr) {
        SendMessageW(pathEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
        SetWindowSubclass(pathEdit_, &SettingsWindow::EditSubclassProc, 1,
                          reinterpret_cast<DWORD_PTR>(this));
    }
    endpointEdit_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 0, 0,
                                    hwnd_,
                                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kEndpointEditId)),
                                    instance, nullptr);
    if (endpointEdit_ != nullptr) {
        SendMessageW(endpointEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
        SetWindowSubclass(endpointEdit_, &SettingsWindow::EditSubclassProc, 2,
                          reinterpret_cast<DWORD_PTR>(this));
    }
    apiKeyEdit_ = CreateWindowExW(0, L"EDIT", L"",
                                  WS_CHILD | ES_AUTOHSCROLL | ES_PASSWORD, 0, 0, 0, 0, hwnd_,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(kApiKeyEditId)),
                                  instance, nullptr);
    if (apiKeyEdit_ != nullptr) {
        SendMessageW(apiKeyEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
        SetWindowSubclass(apiKeyEdit_, &SettingsWindow::EditSubclassProc, 3,
                          reinterpret_cast<DWORD_PTR>(this));
    }

    RefreshAudioDevices();
    UpdateLayout();
    // Guard the initial text fills: SetWindowTextW fires EN_CHANGE, and an
    // unguarded FlushEdits would read the still-empty sibling edits and wipe
    // the loaded endpoint / API key.
    loadingEdit_ = true;
    SetWindowTextW(pathEdit_, settings_.outputDirectory.c_str());
    if (endpointEdit_ != nullptr) {
        SetWindowTextW(endpointEdit_, Utf8ToWide(settings_.aiEndpoint).c_str());
    }
    if (apiKeyEdit_ != nullptr) {
        SetWindowTextW(apiKeyEdit_, Utf8ToWide(settings_.aiApiKey).c_str());
    }
    loadingEdit_ = false;
    SetWindowTextW(hwnd_, title.c_str());
}

void SettingsWindow::OnDpiChanged(UINT dpi) {
    dpi_ = dpi;
    fonts_.Create(dpi_, i18n::CurrentLanguage());
    if (editFont_ != nullptr) DeleteObject(editFont_);
    editFont_ = CreateFontW(-ui::Scale(13, dpi_), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                            i18n::CurrentLanguage() == i18n::Language::ZhCn
                                ? L"Microsoft YaHei UI"
                                : L"Segoe UI");
    if (pathEdit_ != nullptr) {
        SendMessageW(pathEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
    }
    if (endpointEdit_ != nullptr) {
        SendMessageW(endpointEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
    }
    if (apiKeyEdit_ != nullptr) {
        SendMessageW(apiKeyEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
    }
    UpdateLayout();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::LoadSettings() {
    SettingsStore store;
    settings_ = store.Load(nullptr);
    if (settings_.outputDirectory.empty()) {
        settings_.outputDirectory = DefaultOutputDirectory();
    }
    std::error_code ec;
    std::filesystem::create_directories(settings_.outputDirectory, ec);
    i18n::SetLanguage(i18n::LanguageFromSetting(settings_.uiLanguage));
    RefreshSpeechModelStatus();
    RefreshLocalTtsStatus();
}

void SettingsWindow::RefreshLocalTtsStatus() {
    ttsLocalReady_ = ai::LocalTtsAvailable();
}

void SettingsWindow::RefreshSpeechModelStatus() {
    const speech::SpeechModelStatus status =
        speech::LocateSpeechModel(settings_.speechModelDirectory);
    speechModelReady_ = status.ready;
    speechModelDirectory_ =
        status.ready ? status.paths.directory.wstring()
                     : speech::PreferredSpeechModelDirectory().wstring();
}

void SettingsWindow::SaveAndNotify() {
    FlushEdits();
    if (!settings_.outputDirectory.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(settings_.outputDirectory, ec);
    }
    SettingsStore store;
    Settings current = store.Load(nullptr);
    if (current.captionPosition == settings_.captionPosition) {
        // Preserve a position dragged while this window was open; only an
        // explicit anchor change clears the offset.
        settings_.captionOffsetX = current.captionOffsetX;
        settings_.captionOffsetY = current.captionOffsetY;
    }
    store.Save(settings_);
    if (onChanged_) onChanged_();
}

void SettingsWindow::FlushEdits() {
    if (loadingEdit_) return;
    if (pathEdit_ != nullptr) {
        wchar_t text[1024] = {};
        GetWindowTextW(pathEdit_, text, ARRAYSIZE(text));
        settings_.outputDirectory = text;
    }
    if (endpointEdit_ != nullptr) {
        wchar_t text[1024] = {};
        GetWindowTextW(endpointEdit_, text, ARRAYSIZE(text));
        settings_.aiEndpoint = WideToUtf8(text);
    }
    if (apiKeyEdit_ != nullptr) {
        wchar_t text[1024] = {};
        GetWindowTextW(apiKeyEdit_, text, ARRAYSIZE(text));
        settings_.aiApiKey = WideToUtf8(text);
    }
}

void SettingsWindow::ApplyLanguage() {
    i18n::SetLanguage(i18n::LanguageFromSetting(settings_.uiLanguage));
    fonts_.Create(dpi_, i18n::CurrentLanguage());
    if (editFont_ != nullptr) DeleteObject(editFont_);
    editFont_ = CreateFontW(-ui::Scale(13, dpi_), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                            i18n::CurrentLanguage() == i18n::Language::ZhCn
                                ? L"Microsoft YaHei UI"
                                : L"Segoe UI");
    if (pathEdit_ != nullptr) {
        SendMessageW(pathEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
    }
    if (endpointEdit_ != nullptr) {
        SendMessageW(endpointEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
    }
    if (apiKeyEdit_ != nullptr) {
        SendMessageW(apiKeyEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
    }
    const std::wstring title = std::wstring(i18n::Text(i18n::Str::AppName)) + L" - " +
                               i18n::Text(i18n::Str::SettingsTitle);
    SetWindowTextW(hwnd_, title.c_str());
    UpdateLayout();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::RefreshAudioDevices() {
    audio::ComScope com;
    outputDevices_ = audio::EnumerateEndpoints(eRender);
    inputDevices_ = audio::EnumerateEndpoints(eCapture);
    defaultOutputName_ = audio::DefaultEndpointName(eRender);
    defaultInputName_ = audio::DefaultEndpointName(eCapture);
}

std::wstring SettingsWindow::DeviceLabel(bool output) const {
    const auto& devices = output ? outputDevices_ : inputDevices_;
    const std::wstring& id =
        output ? settings_.audioOutputDeviceId : settings_.audioInputDeviceId;
    if (!id.empty()) {
        for (const auto& device : devices) {
            if (device.id == id) return device.name;
        }
    }
    const std::wstring& defaultName = output ? defaultOutputName_ : defaultInputName_;
    if (defaultName.empty()) return i18n::Text(i18n::Str::DefaultDevicePrefix);
    return i18n::Format(i18n::Str::DefaultDeviceLabel, {defaultName});
}

void SettingsWindow::ShowPage(Page page) {
    FlushEdits();
    page_ = page;
    if (page == Page::Audio) RefreshAudioDevices();
    if (page == Page::Ai) {
        RefreshSpeechModelStatus();
        RefreshLocalTtsStatus();
    }
    loadingEdit_ = true;
    if (pathEdit_ != nullptr) {
        SetWindowTextW(pathEdit_, settings_.outputDirectory.c_str());
    }
    if (endpointEdit_ != nullptr) {
        SetWindowTextW(endpointEdit_, Utf8ToWide(settings_.aiEndpoint).c_str());
    }
    if (apiKeyEdit_ != nullptr) {
        SetWindowTextW(apiKeyEdit_, Utf8ToWide(settings_.aiApiKey).c_str());
    }
    loadingEdit_ = false;
    UpdateLayout();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::UpdateLayout() {
    RECT rc = {};
    GetClientRect(hwnd_, &rc);
    const float width = static_cast<float>(rc.right - rc.left);
    const float height = static_cast<float>(rc.bottom - rc.top);
    if (width <= 0.0f || height <= 0.0f) return;
    const auto S = [&](int value) { return ui::ScaleF(static_cast<float>(value), dpi_); };

    Layout layout;
    layout.titleBar = Gdiplus::RectF(0, 0, width, S(44));
    layout.logo = Gdiplus::RectF(S(16), S(11), S(22), S(22));
    layout.title = Gdiplus::RectF(S(46), S(6), width - S(140), S(32));
    layout.close = Gdiplus::RectF(width - S(44), 0, S(44), S(44));
    layout.minimize = Gdiplus::RectF(width - S(88), 0, S(44), S(44));
    for (int i = 0; i < 6; ++i) {
        layout.nav[i] = Gdiplus::RectF(S(12), S(60) + S(46) * static_cast<float>(i),
                                       S(128), S(40));
    }
    const float contentX = S(164);
    const float contentWidth = width - contentX - S(20);
    layout.content = Gdiplus::RectF(contentX, S(60), contentWidth, height - S(76));

    const float contentTop = S(64);
    if (page_ == Page::General) {
        layout.saveLabel = Gdiplus::RectF(contentX, contentTop, contentWidth, S(18));
        layout.saveField = Gdiplus::RectF(contentX, contentTop + S(24),
                                          contentWidth - S(90), S(34));
        layout.browse = Gdiplus::RectF(contentX + contentWidth - S(80),
                                       contentTop + S(24), S(80), S(34));
        layout.fileNameLabel =
            Gdiplus::RectF(contentX, contentTop + S(72), contentWidth, S(18));
        layout.fileNameField =
            Gdiplus::RectF(contentX, contentTop + S(96), contentWidth, S(34));
        layout.fileNameNote =
            Gdiplus::RectF(contentX, contentTop + S(136), contentWidth, S(18));
        layout.afterLabel =
            Gdiplus::RectF(contentX, contentTop + S(170), contentWidth, S(18));
        layout.notificationBox =
            Gdiplus::RectF(contentX, contentTop + S(196), S(18), S(18));
        layout.notificationLabel =
            Gdiplus::RectF(contentX + S(30), contentTop + S(194), contentWidth, S(22));
        layout.autoOpenBox =
            Gdiplus::RectF(contentX, contentTop + S(224), S(18), S(18));
        layout.autoOpenLabel =
            Gdiplus::RectF(contentX + S(30), contentTop + S(222), contentWidth, S(22));
        layout.trayBox = Gdiplus::RectF(contentX, contentTop + S(252), S(18), S(18));
        layout.trayLabel =
            Gdiplus::RectF(contentX + S(30), contentTop + S(250), contentWidth, S(22));
        layout.trayNote =
            Gdiplus::RectF(contentX + S(30), contentTop + S(272), contentWidth, S(18));
        layout.autoUpdateBox =
            Gdiplus::RectF(contentX, contentTop + S(304), S(18), S(18));
        layout.autoUpdateLabel =
            Gdiplus::RectF(contentX + S(30), contentTop + S(302), contentWidth, S(22));
        layout.autoUpdateNote =
            Gdiplus::RectF(contentX + S(30), contentTop + S(324), contentWidth, S(18));
        layout.languageLabel =
            Gdiplus::RectF(contentX, contentTop + S(356), contentWidth, S(18));
        layout.languageField =
            Gdiplus::RectF(contentX, contentTop + S(380), S(240), S(34));
        layout.themeLabel =
            Gdiplus::RectF(contentX, contentTop + S(424), contentWidth, S(18));
        layout.themeField =
            Gdiplus::RectF(contentX, contentTop + S(448), S(240), S(34));
    } else if (page_ == Page::Audio) {
        layout.audioHint = Gdiplus::RectF(contentX, contentTop, contentWidth, S(42));
        for (int i = 0; i < 2; ++i) {
            const float y = contentTop + S(54) + S(108) * static_cast<float>(i);
            layout.audioCard[i] = Gdiplus::RectF(contentX, y, contentWidth, S(98));
            layout.audioTitle[i] =
                Gdiplus::RectF(contentX + S(16), y + S(10), contentWidth - S(100), S(26));
            layout.audioToggle[i] = Gdiplus::RectF(
                contentX + contentWidth - S(58), y + S(10), S(42), S(24));
            layout.audioDevice[i] =
                Gdiplus::RectF(contentX + S(16), y + S(48), contentWidth - S(32), S(32));
        }
    } else if (page_ == Page::Captions) {
        layout.captionsHint =
            Gdiplus::RectF(contentX, contentTop, contentWidth, S(38));
        layout.transcriptBox =
            Gdiplus::RectF(contentX, contentTop + S(48), S(18), S(18));
        layout.transcriptLabel =
            Gdiplus::RectF(contentX + S(30), contentTop + S(46), contentWidth - S(30),
                           S(22));
        layout.transcriptNote =
            Gdiplus::RectF(contentX + S(30), contentTop + S(68), contentWidth - S(108),
                           S(18));
        layout.modelDownloadButton =
            Gdiplus::RectF(contentX + contentWidth - S(72), contentTop + S(64), S(72),
                           S(24));
        layout.liveCaptionBox =
            Gdiplus::RectF(contentX, contentTop + S(98), S(18), S(18));
        layout.liveCaptionLabel =
            Gdiplus::RectF(contentX + S(30), contentTop + S(96), contentWidth - S(30),
                           S(22));
        layout.liveCaptionNote =
            Gdiplus::RectF(contentX + S(30), contentTop + S(118), contentWidth - S(30),
                           S(18));
        layout.postTranscriptBox =
            Gdiplus::RectF(contentX, contentTop + S(146), S(18), S(18));
        layout.postTranscriptLabel =
            Gdiplus::RectF(contentX + S(30), contentTop + S(144), contentWidth - S(30),
                           S(22));
        layout.postTranscriptNote =
            Gdiplus::RectF(contentX + S(30), contentTop + S(166), contentWidth - S(30),
                           S(18));
        layout.captionStyleLabel =
            Gdiplus::RectF(contentX, contentTop + S(196), contentWidth, S(18));
        layout.captionFontLabel =
            Gdiplus::RectF(contentX, contentTop + S(220), S(190), S(18));
        layout.captionFontField =
            Gdiplus::RectF(contentX, contentTop + S(238), S(190), S(34));
        layout.captionSizeLabel =
            Gdiplus::RectF(contentX + S(210), contentTop + S(220), S(90), S(18));
        layout.captionSizeField =
            Gdiplus::RectF(contentX + S(210), contentTop + S(238), S(90), S(34));
        layout.captionColorLabel =
            Gdiplus::RectF(contentX, contentTop + S(278), S(190), S(18));
        layout.captionColorField =
            Gdiplus::RectF(contentX, contentTop + S(296), S(190), S(34));
        layout.captionPositionLabel =
            Gdiplus::RectF(contentX + S(210), contentTop + S(278), S(160), S(18));
        layout.captionPositionField =
            Gdiplus::RectF(contentX + S(210), contentTop + S(296), S(160), S(34));
        layout.translationBox =
            Gdiplus::RectF(contentX, contentTop + S(344), S(18), S(18));
        layout.translationLabel =
            Gdiplus::RectF(contentX + S(30), contentTop + S(342), contentWidth - S(30),
                           S(22));
        layout.translationLanguageLabel =
            Gdiplus::RectF(contentX, contentTop + S(374), S(200), S(18));
        layout.translationLanguageField =
            Gdiplus::RectF(contentX, contentTop + S(394), S(220), S(34));
        layout.translationNote =
            Gdiplus::RectF(contentX, contentTop + S(436), contentWidth, S(48));
    } else if (page_ == Page::Recording) {
        layout.recordingHint = Gdiplus::RectF(contentX, contentTop, contentWidth, S(40));
        layout.qualityLabel =
            Gdiplus::RectF(contentX, contentTop + S(50), contentWidth, S(18));
        layout.qualityField =
            Gdiplus::RectF(contentX, contentTop + S(74), S(300), S(34));
        layout.encoderLabel =
            Gdiplus::RectF(contentX, contentTop + S(118), contentWidth, S(18));
        layout.encoderField =
            Gdiplus::RectF(contentX, contentTop + S(142), S(300), S(34));
        layout.cursorBox =
            Gdiplus::RectF(contentX, contentTop + S(194), S(18), S(18));
        layout.cursorLabel =
            Gdiplus::RectF(contentX + S(30), contentTop + S(192), contentWidth, S(22));
        layout.previewBox =
            Gdiplus::RectF(contentX, contentTop + S(226), S(18), S(18));
        layout.previewLabel =
            Gdiplus::RectF(contentX + S(30), contentTop + S(224), contentWidth, S(22));
    } else if (page_ == Page::Ai) {
        const float labelWidth = S(108);
        const float fieldX = contentX + labelWidth;
        const float fieldWidth = contentWidth - labelWidth;
        layout.aiHint = Gdiplus::RectF(contentX, contentTop, contentWidth, S(32));
        layout.aiProviderLabel =
            Gdiplus::RectF(contentX, contentTop + S(38), labelWidth, S(30));
        layout.aiProviderField =
            Gdiplus::RectF(fieldX, contentTop + S(38), fieldWidth, S(30));
        layout.aiEndpointLabel =
            Gdiplus::RectF(contentX, contentTop + S(72), labelWidth, S(30));
        layout.aiEndpointField =
            Gdiplus::RectF(fieldX, contentTop + S(72), fieldWidth, S(30));
        layout.aiApiKeyLabel =
            Gdiplus::RectF(contentX, contentTop + S(106), labelWidth, S(30));
        layout.aiApiKeyField =
            Gdiplus::RectF(fieldX, contentTop + S(106), fieldWidth - S(104), S(30));
        layout.aiFetchButton = Gdiplus::RectF(contentX + contentWidth - S(96),
                                              contentTop + S(106), S(96), S(30));
        layout.aiStatus =
            Gdiplus::RectF(fieldX, contentTop + S(140), fieldWidth, S(16));
        layout.aiSectionModels =
            Gdiplus::RectF(contentX, contentTop + S(162), contentWidth, S(18));
        layout.aiSummaryLabel =
            Gdiplus::RectF(contentX, contentTop + S(186), labelWidth, S(30));
        layout.aiSummaryField =
            Gdiplus::RectF(fieldX, contentTop + S(186), fieldWidth, S(30));
        layout.aiSummaryNote =
            Gdiplus::RectF(fieldX, contentTop + S(217), fieldWidth, S(32));
        layout.aiTranslationLabel =
            Gdiplus::RectF(contentX, contentTop + S(252), labelWidth, S(30));
        layout.aiTranslationField =
            Gdiplus::RectF(fieldX, contentTop + S(252), fieldWidth, S(30));
        layout.aiTranslationNote =
            Gdiplus::RectF(fieldX, contentTop + S(283), fieldWidth, S(32));
        layout.aiSttLabel =
            Gdiplus::RectF(contentX, contentTop + S(318), labelWidth, S(30));
        layout.aiSttLocal =
            Gdiplus::RectF(fieldX, contentTop + S(318), S(60), S(30));
        layout.aiSttCloud =
            Gdiplus::RectF(fieldX + S(62), contentTop + S(318), S(60), S(30));
        layout.aiSttModel = Gdiplus::RectF(fieldX + S(128), contentTop + S(318),
                                           fieldWidth - S(128), S(30));
        layout.aiSttNote =
            Gdiplus::RectF(fieldX, contentTop + S(349), fieldWidth, S(32));
        layout.aiTtsLabel =
            Gdiplus::RectF(contentX, contentTop + S(384), labelWidth, S(30));
        layout.aiTtsLocal =
            Gdiplus::RectF(fieldX, contentTop + S(384), S(60), S(30));
        layout.aiTtsCloud =
            Gdiplus::RectF(fieldX + S(62), contentTop + S(384), S(60), S(30));
        layout.aiTtsModel = Gdiplus::RectF(fieldX + S(128), contentTop + S(384),
                                           fieldWidth - S(128), S(30));
        layout.aiTtsNote =
            Gdiplus::RectF(fieldX, contentTop + S(415), fieldWidth, S(32));
        layout.aiTtsPreview =
            Gdiplus::RectF(fieldX, contentTop + S(452), S(88), S(28));
        layout.aiTtsStatus = Gdiplus::RectF(fieldX + S(96), contentTop + S(452),
                                            fieldWidth - S(96), S(28));
    } else {
        layout.aboutLogo = Gdiplus::RectF(contentX, contentTop, S(44), S(44));
        layout.aboutTitle =
            Gdiplus::RectF(contentX + S(60), contentTop - S(2), contentWidth - S(60), S(28));
        layout.aboutVersion =
            Gdiplus::RectF(contentX + S(60), contentTop + S(24), contentWidth - S(60), S(18));
        layout.aboutBuild =
            Gdiplus::RectF(contentX + S(60), contentTop + S(44), contentWidth - S(60), S(18));
        layout.aboutDescription =
            Gdiplus::RectF(contentX, contentTop + S(72), contentWidth, S(58));
        layout.aboutAuthorLabel =
            Gdiplus::RectF(contentX, contentTop + S(138), contentWidth, S(18));
        layout.aboutAuthorName =
            Gdiplus::RectF(contentX, contentTop + S(158), contentWidth, S(20));
        layout.aboutAuthorSite =
            Gdiplus::RectF(contentX, contentTop + S(180), contentWidth, S(20));
        layout.aboutAuthorGithub =
            Gdiplus::RectF(contentX, contentTop + S(200), contentWidth, S(20));
        layout.aboutDiagnostics =
            Gdiplus::RectF(contentX, contentTop + S(236), S(160), S(38));
        layout.aboutLogs =
            Gdiplus::RectF(contentX + S(172), contentTop + S(236), S(160), S(38));
        layout.aboutLicense =
            Gdiplus::RectF(contentX, contentTop + S(286), contentWidth, S(34));
    }
    layout_ = layout;

    if (pathEdit_ != nullptr) {
        if (page_ == Page::General) {
            MoveWindow(pathEdit_, static_cast<int>(layout_.saveField.X) + ui::Scale(10, dpi_),
                       static_cast<int>(layout_.saveField.Y) + ui::Scale(7, dpi_),
                       static_cast<int>(layout_.saveField.Width) - ui::Scale(20, dpi_),
                       ui::Scale(20, dpi_), TRUE);
            ShowWindow(pathEdit_, SW_SHOW);
        } else {
            ShowWindow(pathEdit_, SW_HIDE);
        }
    }
    if (endpointEdit_ != nullptr) {
        if (page_ == Page::Ai) {
            MoveWindow(endpointEdit_, static_cast<int>(layout_.aiEndpointField.X) + ui::Scale(10, dpi_),
                       static_cast<int>(layout_.aiEndpointField.Y) + ui::Scale(7, dpi_),
                       static_cast<int>(layout_.aiEndpointField.Width) - ui::Scale(20, dpi_),
                       ui::Scale(20, dpi_), TRUE);
            ShowWindow(endpointEdit_, SW_SHOW);
        } else {
            ShowWindow(endpointEdit_, SW_HIDE);
        }
    }
    if (apiKeyEdit_ != nullptr) {
        if (page_ == Page::Ai) {
            MoveWindow(apiKeyEdit_, static_cast<int>(layout_.aiApiKeyField.X) + ui::Scale(10, dpi_),
                       static_cast<int>(layout_.aiApiKeyField.Y) + ui::Scale(7, dpi_),
                       static_cast<int>(layout_.aiApiKeyField.Width) - ui::Scale(20, dpi_),
                       ui::Scale(20, dpi_), TRUE);
            ShowWindow(apiKeyEdit_, SW_SHOW);
        } else {
            ShowWindow(apiKeyEdit_, SW_HIDE);
        }
    }

    BuildHits();
}

void SettingsWindow::BuildHits() {
    hits_.clear();
    auto add = [&](Hit id, const Gdiplus::RectF& rect) {
        if (IsHitEnabled(id)) hits_.push_back(HitTarget{id, rect});
    };
    add(Hit::NavGeneral, layout_.nav[0]);
    add(Hit::NavAudio, layout_.nav[1]);
    add(Hit::NavRecording, layout_.nav[2]);
    add(Hit::NavCaptions, layout_.nav[3]);
    add(Hit::NavAi, layout_.nav[4]);
    add(Hit::NavAbout, layout_.nav[5]);

    if (page_ == Page::General) {
        add(Hit::Browse, layout_.browse);
        add(Hit::Notification,
            Gdiplus::RectF(layout_.notificationBox.X, layout_.notificationBox.Y,
                           layout_.notificationLabel.GetRight() -
                               layout_.notificationBox.X,
                           layout_.notificationBox.Height));
        add(Hit::AutoOpen,
            Gdiplus::RectF(layout_.autoOpenBox.X, layout_.autoOpenBox.Y,
                           layout_.autoOpenLabel.GetRight() - layout_.autoOpenBox.X,
                           layout_.autoOpenBox.Height));
        add(Hit::MinimizeTray,
            Gdiplus::RectF(layout_.trayBox.X, layout_.trayBox.Y,
                           layout_.trayLabel.GetRight() - layout_.trayBox.X,
                           layout_.trayBox.Height));
        add(Hit::AutoUpdate,
            Gdiplus::RectF(layout_.autoUpdateBox.X, layout_.autoUpdateBox.Y,
                           layout_.autoUpdateLabel.GetRight() - layout_.autoUpdateBox.X,
                           layout_.autoUpdateBox.Height));
        add(Hit::Language, layout_.languageField);
        add(Hit::Theme, layout_.themeField);
    } else if (page_ == Page::Audio) {
        add(Hit::SystemAudio, layout_.audioToggle[0]);
        add(Hit::OutputDevice, layout_.audioDevice[0]);
        add(Hit::Mic, layout_.audioToggle[1]);
        add(Hit::InputDevice, layout_.audioDevice[1]);
    } else if (page_ == Page::Recording) {
        add(Hit::Quality, layout_.qualityField);
        add(Hit::Encoder, layout_.encoderField);
        add(Hit::Cursor,
            Gdiplus::RectF(layout_.cursorBox.X, layout_.cursorBox.Y,
                           layout_.cursorLabel.GetRight() - layout_.cursorBox.X,
                           layout_.cursorBox.Height));
        add(Hit::Preview,
            Gdiplus::RectF(layout_.previewBox.X, layout_.previewBox.Y,
                           layout_.previewLabel.GetRight() - layout_.previewBox.X,
                           layout_.previewBox.Height));
    } else if (page_ == Page::Captions) {
        add(Hit::Transcript,
            Gdiplus::RectF(layout_.transcriptBox.X, layout_.transcriptBox.Y,
                           layout_.transcriptLabel.GetRight() - layout_.transcriptBox.X,
                           layout_.transcriptBox.Height));
        add(Hit::LiveCaptions,
            Gdiplus::RectF(layout_.liveCaptionBox.X, layout_.liveCaptionBox.Y,
                           layout_.liveCaptionLabel.GetRight() - layout_.liveCaptionBox.X,
                           layout_.liveCaptionBox.Height));
        add(Hit::PostTranscript,
            Gdiplus::RectF(layout_.postTranscriptBox.X, layout_.postTranscriptBox.Y,
                           layout_.postTranscriptLabel.GetRight() -
                               layout_.postTranscriptBox.X,
                           layout_.postTranscriptBox.Height));
        if (!speechModelReady_) add(Hit::DownloadModel, layout_.modelDownloadButton);
        add(Hit::CaptionFont, layout_.captionFontField);
        add(Hit::CaptionSize, layout_.captionSizeField);
        add(Hit::CaptionColor, layout_.captionColorField);
        add(Hit::CaptionPosition, layout_.captionPositionField);
        add(Hit::Translation,
            Gdiplus::RectF(layout_.translationBox.X, layout_.translationBox.Y,
                           layout_.translationLabel.GetRight() - layout_.translationBox.X,
                           layout_.translationBox.Height));
        add(Hit::TranslationLanguage, layout_.translationLanguageField);
    } else if (page_ == Page::Ai) {
        add(Hit::AiProvider, layout_.aiProviderField);
        add(Hit::AiFetchModels, layout_.aiFetchButton);
        add(Hit::AiSummaryModel, layout_.aiSummaryField);
        add(Hit::AiTranslationModel, layout_.aiTranslationField);
        add(Hit::AiSttLocal, layout_.aiSttLocal);
        add(Hit::AiSttCloud, layout_.aiSttCloud);
        if (ai::IsCloudSpeechToText(settings_)) add(Hit::AiSttModel, layout_.aiSttModel);
        add(Hit::AiTtsLocal, layout_.aiTtsLocal);
        add(Hit::AiTtsCloud, layout_.aiTtsCloud);
        if (ai::IsCloudTts(settings_)) add(Hit::AiTtsModel, layout_.aiTtsModel);
        add(Hit::AiTtsPreview, layout_.aiTtsPreview);
    } else {
        add(Hit::Diagnostics, layout_.aboutDiagnostics);
        add(Hit::Logs, layout_.aboutLogs);
        add(Hit::AuthorSite, layout_.aboutAuthorSite);
        add(Hit::AuthorGithub, layout_.aboutAuthorGithub);
    }
    add(Hit::MinimizeButton, layout_.minimize);
    add(Hit::CloseButton, layout_.close);

    auto stillValid = [&](Hit id) {
        return std::any_of(hits_.begin(), hits_.end(),
                           [id](const HitTarget& hit) { return hit.id == id; });
    };
    if (hover_ != Hit::None && !stillValid(hover_)) hover_ = Hit::None;
    if (pressed_ != Hit::None && !stillValid(pressed_)) pressed_ = Hit::None;
    if (focus_ != Hit::None && !stillValid(focus_)) focus_ = Hit::None;
}

SettingsWindow::Hit SettingsWindow::HitTest(POINT point) const {
    for (const HitTarget& hit : hits_) {
        if (static_cast<float>(point.x) >= hit.rect.X &&
            static_cast<float>(point.x) < hit.rect.GetRight() &&
            static_cast<float>(point.y) >= hit.rect.Y &&
            static_cast<float>(point.y) < hit.rect.GetBottom()) {
            return hit.id;
        }
    }
    return Hit::None;
}

bool SettingsWindow::IsHitEnabled(Hit id) const {
    switch (id) {
        case Hit::None:
            return false;
        default:
            return true;
    }
}

void SettingsWindow::SetHover(Hit hit) {
    if (hover_ == hit) return;
    hover_ = hit;
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::Activate(Hit id) {
    switch (id) {
        case Hit::CloseButton:
            PostMessageW(hwnd_, WM_CLOSE, 0, 0);
            break;
        case Hit::MinimizeButton:
            ShowWindow(hwnd_, SW_MINIMIZE);
            break;
        case Hit::NavGeneral:
            ShowPage(Page::General);
            break;
        case Hit::NavAudio:
            ShowPage(Page::Audio);
            break;
        case Hit::NavRecording:
            ShowPage(Page::Recording);
            break;
        case Hit::NavCaptions:
            ShowPage(Page::Captions);
            break;
        case Hit::NavAi:
            ShowPage(Page::Ai);
            break;
        case Hit::NavAbout:
            ShowPage(Page::About);
            break;
        case Hit::Browse:
            BrowseForFolder();
            break;
        case Hit::Notification:
            settings_.showCompletionNotification = !settings_.showCompletionNotification;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Hit::AutoOpen:
            settings_.autoOpenOutputFolder = !settings_.autoOpenOutputFolder;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Hit::MinimizeTray:
            settings_.minimizeToTray = !settings_.minimizeToTray;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Hit::AutoUpdate:
            settings_.autoCheckUpdates = !settings_.autoCheckUpdates;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Hit::Language:
            ShowLanguageMenu();
            break;
        case Hit::Theme:
            ShowThemeMenu();
            break;
        case Hit::LiveCaptions:
            if (!settings_.generateTranscript) {
                ui::dialog::Show(hwnd_,
                            i18n::Text(i18n::Str::SettingsLiveCaptionsNeedsTranscript),
                            i18n::Text(i18n::Str::SettingsLiveCaptions),
                            MB_OK | MB_ICONINFORMATION);
                break;
            }
            settings_.showLiveCaptions = !settings_.showLiveCaptions;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Hit::CaptionFont:
            ShowCaptionFontMenu();
            break;
        case Hit::CaptionSize:
            ShowCaptionSizeMenu();
            break;
        case Hit::CaptionColor:
            ShowCaptionColorMenu();
            break;
        case Hit::CaptionPosition:
            ShowCaptionPositionMenu();
            break;
        case Hit::DownloadModel:
            pendingModelEnable_ = PendingModelEnable::Transcript;
            ShowModelDownload();
            break;
        case Hit::Translation:
            if (!settings_.generateTranscript || !settings_.showLiveCaptions) {
                ui::dialog::Show(hwnd_,
                            i18n::Text(i18n::Str::SettingsTranslationNeedsCaptions),
                            i18n::Text(i18n::Str::SettingsTranslation),
                            MB_OK | MB_ICONINFORMATION);
                break;
            }
            settings_.translateCaptions = !settings_.translateCaptions;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Hit::TranslationLanguage:
            ShowTranslationLanguageMenu();
            break;
        case Hit::Transcript: {
            const bool enabling = !settings_.generateTranscript;
            if (enabling) {
                if (!settings_.recordSystemAudio && !settings_.recordMicrophone) {
                    ui::dialog::Show(hwnd_,
                                i18n::Text(i18n::Str::SettingsTranscriptAudioRequired),
                                i18n::Text(i18n::Str::SettingsTranscript),
                                MB_OK | MB_ICONINFORMATION);
                    break;
                }
                RefreshSpeechModelStatus();
                if (!speechModelReady_) {
                    const int choice = ui::dialog::Show(
                        hwnd_, i18n::Text(i18n::Str::ModelDownloadPromptBody),
                        i18n::Text(i18n::Str::ModelDownloadPromptTitle),
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON1);
                    if (choice == IDYES) {
                        pendingModelEnable_ = PendingModelEnable::Transcript;
                        ShowModelDownload();
                    }
                    break;
                }
            }
            settings_.generateTranscript = enabling;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        }
        case Hit::PostTranscript: {
            const bool enabling = !settings_.generateTranscriptAfterRecording;
            if (enabling) {
                if (!settings_.recordSystemAudio && !settings_.recordMicrophone) {
                    ui::dialog::Show(hwnd_,
                                i18n::Text(i18n::Str::SettingsTranscriptAudioRequired),
                                i18n::Text(i18n::Str::SettingsPostTranscript),
                                MB_OK | MB_ICONINFORMATION);
                    break;
                }
                RefreshSpeechModelStatus();
                const ai::Readiness readiness =
                    ai::CheckSpeechToText(settings_, speechModelReady_);
                if (readiness != ai::Readiness::Ready) {
                    if (ai::IsCloudSpeechToText(settings_)) {
                        ui::dialog::Show(hwnd_,
                                    ReadinessMessage(ai::ModelRole::SpeechToText, readiness).c_str(),
                                    i18n::Text(i18n::Str::AiCloudConfigInvalidTitle),
                                    MB_OK | MB_ICONWARNING);
                        break;
                    }
                    const int choice = ui::dialog::Show(
                        hwnd_, i18n::Text(i18n::Str::ModelDownloadPromptBody),
                        i18n::Text(i18n::Str::ModelDownloadPromptTitle),
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON1);
                    if (choice == IDYES) {
                        pendingModelEnable_ = PendingModelEnable::PostTranscript;
                        ShowModelDownload();
                    }
                    break;
                }
            }
            settings_.generateTranscriptAfterRecording = enabling;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        }
        case Hit::AiProvider:
            ShowAiProviderMenu();
            break;
        case Hit::AiFetchModels:
            FetchAiModels();
            break;
        case Hit::AiSummaryModel:
            ShowModelMenu(ai::ModelRole::Summary, layout_.aiSummaryField);
            break;
        case Hit::AiTranslationModel:
            ShowModelMenu(ai::ModelRole::Translation, layout_.aiTranslationField);
            break;
        case Hit::AiSttLocal:
            SetAiSource(true, "local");
            break;
        case Hit::AiSttCloud:
            SetAiSource(true, "cloud");
            break;
        case Hit::AiSttModel:
            ShowModelMenu(ai::ModelRole::SpeechToText, layout_.aiSttModel);
            break;
        case Hit::AiTtsLocal:
            SetAiSource(false, "local");
            break;
        case Hit::AiTtsCloud:
            SetAiSource(false, "cloud");
            break;
        case Hit::AiTtsModel:
            ShowModelMenu(ai::ModelRole::TextToSpeech, layout_.aiTtsModel);
            break;
        case Hit::AiTtsPreview:
            StartTtsPreview();
            break;
        case Hit::SystemAudio:
            settings_.recordSystemAudio = !settings_.recordSystemAudio;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Hit::Mic:
            settings_.recordMicrophone = !settings_.recordMicrophone;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Hit::OutputDevice:
            ShowDeviceMenu(true);
            break;
        case Hit::InputDevice:
            ShowDeviceMenu(false);
            break;
        case Hit::Quality:
            ShowQualityMenu();
            break;
        case Hit::Encoder:
            ShowEncoderMenu();
            break;
        case Hit::Cursor:
            settings_.captureCursor = !settings_.captureCursor;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Hit::Preview:
            settings_.showPreview = !settings_.showPreview;
            SaveAndNotify();
            InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Hit::Diagnostics:
            ShowDiagnostics();
            break;
        case Hit::Logs:
            OpenLogs();
            break;
        case Hit::AuthorSite:
            ShellExecuteW(hwnd_, L"open", kAuthorSiteUrl, nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case Hit::AuthorGithub:
            ShellExecuteW(hwnd_, L"open", kAuthorGithubUrl, nullptr, nullptr, SW_SHOWNORMAL);
            break;
        default:
            break;
    }
}

void SettingsWindow::CycleFocus(bool backwards) {
    if (hits_.empty()) return;
    int index = -1;
    for (size_t i = 0; i < hits_.size(); ++i) {
        if (hits_[i].id == focus_) {
            index = static_cast<int>(i);
            break;
        }
    }
    if (index < 0) {
        index = backwards ? static_cast<int>(hits_.size()) - 1 : 0;
    } else {
        index += backwards ? -1 : 1;
        if (index < 0) index = static_cast<int>(hits_.size()) - 1;
        if (index >= static_cast<int>(hits_.size())) index = 0;
    }
    focus_ = hits_[static_cast<size_t>(index)].id;
    keyboardFocus_ = true;
    SetFocus(hwnd_);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowLanguageMenu() {
    int current = 0;
    if (settings_.uiLanguage == "zh-CN") current = 1;
    else if (settings_.uiLanguage == "en-US") current = 2;
    std::vector<menu::Item> items;
    items.push_back({i18n::Text(i18n::Str::LanguageSystem), L"", ui::Icon::Globe,
                     kCmdLanguageBase, true, current == 0, false, false});
    items.push_back({i18n::Text(i18n::Str::LanguageChinese), L"", ui::Icon::Globe,
                     kCmdLanguageBase + 1, true, current == 1, false, false});
    items.push_back({i18n::Text(i18n::Str::LanguageEnglish), L"", ui::Icon::Globe,
                     kCmdLanguageBase + 2, true, current == 2, false, false});
    POINT point = {static_cast<LONG>(layout_.languageField.X),
                   static_cast<LONG>(layout_.languageField.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < kCmdLanguageBase) return;
    const UINT index = command - kCmdLanguageBase;
    settings_.uiLanguage = index == 1 ? "zh-CN" : (index == 2 ? "en-US" : "system");
    SaveAndNotify();
    ApplyLanguage();
}

void SettingsWindow::ShowThemeMenu() {
    const ui::ThemeMode mode = ui::theme::ModeFromString(settings_.uiTheme);
    const int current = mode == ui::ThemeMode::Dark ? 2 : (mode == ui::ThemeMode::Light ? 1 : 0);
    std::vector<menu::Item> items;
    items.push_back({i18n::Text(i18n::Str::ThemeSystem), L"", ui::Icon::None,
                     kCmdThemeBase, true, current == 0, false, false});
    items.push_back({i18n::Text(i18n::Str::ThemeLight), L"", ui::Icon::None,
                     kCmdThemeBase + 1, true, current == 1, false, false});
    items.push_back({i18n::Text(i18n::Str::ThemeDark), L"", ui::Icon::None,
                     kCmdThemeBase + 2, true, current == 2, false, false});
    POINT point = {static_cast<LONG>(layout_.themeField.X),
                   static_cast<LONG>(layout_.themeField.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < kCmdThemeBase) return;
    const UINT index = command - kCmdThemeBase;
    settings_.uiTheme = index == 1 ? "light" : (index == 2 ? "dark" : "system");
    // Apply before saving so the repaint that follows already uses the palette.
    ui::theme::Apply(ui::theme::ModeFromString(settings_.uiTheme));
    SaveAndNotify();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowQualityMenu() {    int current = settings_.preset == QualityPresetName::Low
                      ? 0
                      : (settings_.preset == QualityPresetName::High ? 2 : 1);
    std::vector<menu::Item> items;
    items.push_back({i18n::Text(i18n::Str::QualityLow), L"", ui::Icon::None,
                     kCmdQualityBase, true, current == 0, false, false});
    items.push_back({i18n::Text(i18n::Str::QualityStandard), L"", ui::Icon::None,
                     kCmdQualityBase + 1, true, current == 1, false, false});
    items.push_back({i18n::Text(i18n::Str::QualityHigh), L"", ui::Icon::None,
                     kCmdQualityBase + 2, true, current == 2, false, false});
    POINT point = {static_cast<LONG>(layout_.qualityField.X),
                   static_cast<LONG>(layout_.qualityField.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < kCmdQualityBase) return;
    settings_.preset = command - kCmdQualityBase == 0
                           ? QualityPresetName::Low
                           : (command - kCmdQualityBase == 2 ? QualityPresetName::High
                                                             : QualityPresetName::Standard);
    SaveAndNotify();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowEncoderMenu() {
    const int current = settings_.encoderPreference == "hardware"
                            ? 1
                            : (settings_.encoderPreference == "software" ? 2 : 0);
    std::vector<menu::Item> items;
    items.push_back({i18n::Text(i18n::Str::EncoderAuto), L"", ui::Icon::None,
                     kCmdEncoderBase, true, current == 0, false, false});
    items.push_back({i18n::Text(i18n::Str::EncoderHardware), L"", ui::Icon::None,
                     kCmdEncoderBase + 1, true, current == 1, false, false});
    items.push_back({i18n::Text(i18n::Str::EncoderSoftware), L"", ui::Icon::None,
                     kCmdEncoderBase + 2, true, current == 2, false, false});
    POINT point = {static_cast<LONG>(layout_.encoderField.X),
                   static_cast<LONG>(layout_.encoderField.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < kCmdEncoderBase) return;
    const UINT index = command - kCmdEncoderBase;
    settings_.encoderPreference = index == 1 ? "hardware" : (index == 2 ? "software" : "auto");
    SaveAndNotify();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowCaptionFontMenu() {
    const struct {
        const char* key;
        i18n::Str label;
    } options[] = {
        {"yahei", i18n::Str::CaptionFontYahei},
        {"segoe", i18n::Str::CaptionFontSegoe},
        {"simsun", i18n::Str::CaptionFontSimSun},
        {"arial", i18n::Str::CaptionFontArial},
    };
    int current = 0;
    std::vector<menu::Item> items;
    for (int i = 0; i < 4; ++i) {
        if (settings_.captionFont == options[i].key) current = i;
        items.push_back({i18n::Text(options[i].label), L"", ui::Icon::None,
                         kCmdCaptionFontBase + static_cast<UINT>(i), true,
                         current == i, false, false});
    }
    POINT point = {static_cast<LONG>(layout_.captionFontField.X),
                   static_cast<LONG>(layout_.captionFontField.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < kCmdCaptionFontBase) return;
    settings_.captionFont = options[command - kCmdCaptionFontBase].key;
    SaveAndNotify();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowCaptionSizeMenu() {
    const int sizes[] = {16, 20, 22, 26, 32};
    int current = 2;
    std::vector<menu::Item> items;
    for (int i = 0; i < 5; ++i) {
        if (settings_.captionFontSize == sizes[i]) current = i;
        items.push_back({std::to_wstring(sizes[i]) + L" px", L"", ui::Icon::None,
                         kCmdCaptionSizeBase + static_cast<UINT>(i), true,
                         current == i, false, false});
    }
    POINT point = {static_cast<LONG>(layout_.captionSizeField.X),
                   static_cast<LONG>(layout_.captionSizeField.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < kCmdCaptionSizeBase) return;
    settings_.captionFontSize = sizes[command - kCmdCaptionSizeBase];
    SaveAndNotify();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowCaptionColorMenu() {
    const struct {
        const char* key;
        i18n::Str label;
    } options[] = {
        {"auto", i18n::Str::CaptionColorAuto},
        {"white", i18n::Str::CaptionColorWhite},
        {"yellow", i18n::Str::CaptionColorYellow},
        {"blue", i18n::Str::CaptionColorBlue},
        {"green", i18n::Str::CaptionColorGreen},
        {"orange", i18n::Str::CaptionColorOrange},
    };
    int current = 0;
    std::vector<menu::Item> items;
    for (int i = 0; i < 6; ++i) {
        if (settings_.captionColor == options[i].key) current = i;
        items.push_back({i18n::Text(options[i].label), L"", ui::Icon::None,
                         kCmdCaptionColorBase + static_cast<UINT>(i), true,
                         current == i, false, false});
    }
    POINT point = {static_cast<LONG>(layout_.captionColorField.X),
                   static_cast<LONG>(layout_.captionColorField.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < kCmdCaptionColorBase) return;
    settings_.captionColor = options[command - kCmdCaptionColorBase].key;
    SaveAndNotify();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowCaptionPositionMenu() {
    const struct {
        const char* key;
        i18n::Str label;
    } options[] = {
        {"bottom-center", i18n::Str::CaptionPositionBottomCenter},
        {"top-center", i18n::Str::CaptionPositionTopCenter},
        {"bottom-left", i18n::Str::CaptionPositionBottomLeft},
        {"bottom-right", i18n::Str::CaptionPositionBottomRight},
    };
    int current = 0;
    std::vector<menu::Item> items;
    for (int i = 0; i < 4; ++i) {
        if (settings_.captionPosition == options[i].key) current = i;
        items.push_back({i18n::Text(options[i].label), L"", ui::Icon::None,
                         kCmdCaptionPositionBase + static_cast<UINT>(i), true,
                         current == i, false, false});
    }
    POINT point = {static_cast<LONG>(layout_.captionPositionField.X),
                   static_cast<LONG>(layout_.captionPositionField.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < kCmdCaptionPositionBase) return;
    const std::string chosen = options[command - kCmdCaptionPositionBase].key;
    if (chosen != settings_.captionPosition) {
        settings_.captionPosition = chosen;
        // The anchor is an explicit position choice; forget any drag offset.
        settings_.captionOffsetX = 0;
        settings_.captionOffsetY = 0;
    }
    SaveAndNotify();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowModelDownload() {
    if (modelDownload_) modelDownload_.reset();
    modelDownload_ = std::make_unique<ModelDownloadWindow>(
        hwnd_, [this](const ModelInstallResult& result) {
            RefreshSpeechModelStatus();
            if (result.ok) {
                // Enable only the option that started the download: the
                // transcript and post-recording rows share the same model.
                if (pendingModelEnable_ == PendingModelEnable::Transcript) {
                    settings_.generateTranscript = true;
                } else if (pendingModelEnable_ == PendingModelEnable::PostTranscript) {
                    settings_.generateTranscriptAfterRecording = true;
                }
                pendingModelEnable_ = PendingModelEnable::None;
                SaveAndNotify();
            }
            if (hwnd_ != nullptr) InvalidateRect(hwnd_, nullptr, FALSE);
        });
    modelDownload_->Show();
}

void SettingsWindow::StartModelDownload() {
    if (hwnd_ == nullptr) return;
    // Leave pendingModelEnable_ alone: the caller already had the option on, so
    // a completed download must not flip any checkbox behind the user's back.
    ShowModelDownload();
}

std::wstring SettingsWindow::ReadinessMessage(ai::ModelRole role,
                                              ai::Readiness readiness) const {
    switch (readiness) {
        case ai::Readiness::Ready:
            if (role == ai::ModelRole::SpeechToText) return i18n::Text(i18n::Str::AiSttCloudReady);
            if (role == ai::ModelRole::TextToSpeech) return i18n::Text(i18n::Str::AiTtsCloudReady);
            if (role == ai::ModelRole::Summary) return i18n::Text(i18n::Str::AiSummaryReady);
            return i18n::Text(i18n::Str::AiTranslationReady);
        case ai::Readiness::Disabled:
            return L"";
        case ai::Readiness::LocalModelMissing:
            return i18n::Text(i18n::Str::AiSttLocalMissing);
        case ai::Readiness::LocalEngineMissing:
            return i18n::Text(i18n::Str::AiTtsLocalMissing);
        case ai::Readiness::CloudModelMissing:
            if (role == ai::ModelRole::SpeechToText) {
                return i18n::Text(i18n::Str::AiSttCloudNoModel);
            }
            if (role == ai::ModelRole::TextToSpeech) {
                return i18n::Text(i18n::Str::AiTtsCloudNoModel);
            }
            return i18n::Text(i18n::Str::AiNotSelected);
        case ai::Readiness::CloudModelInvalid:
            if (role == ai::ModelRole::SpeechToText) {
                return i18n::Text(i18n::Str::AiSttCloudInvalid);
            }
            if (role == ai::ModelRole::TextToSpeech) {
                return i18n::Text(i18n::Str::AiTtsCloudInvalid);
            }
            return i18n::Text(i18n::Str::AiChatInvalid);
        case ai::Readiness::CloudEndpointMissing:
            return i18n::Text(i18n::Str::AiNeedEndpoint);
        case ai::Readiness::CloudKeyMissing:
            return i18n::Text(i18n::Str::AiNeedKey);
    }
    return L"";
}

bool SettingsWindow::ModelListMatchesSettings() const {
    if (modelList_.empty()) return false;
    return modelListEndpoint_ == ai::NormalizeEndpoint(settings_.aiEndpoint) &&
           modelListApiKey_ == ai::EndpointConfigFromSettings(settings_).apiKey;
}

bool SettingsWindow::EnsureAiFetchConfig() {
    FlushEdits();
    const std::string endpoint = ai::NormalizeEndpoint(settings_.aiEndpoint);
    const std::string lower = ai::ToLowerAscii(endpoint);
    const bool http = lower.rfind("http://", 0) == 0 || lower.rfind("https://", 0) == 0;
    if (endpoint.empty() || !http) {
        ui::dialog::Show(hwnd_, i18n::Text(i18n::Str::AiNeedEndpoint),
                         i18n::Text(i18n::Str::AiCloudConfigInvalidTitle),
                         MB_OK | MB_ICONWARNING);
        return false;
    }
    if (ai::ProviderRequiresKey(settings_.aiProvider) &&
        ai::EndpointConfigFromSettings(settings_).apiKey.empty()) {
        ui::dialog::Show(hwnd_, i18n::Text(i18n::Str::AiNeedKey),
                         i18n::Text(i18n::Str::AiCloudConfigInvalidTitle),
                         MB_OK | MB_ICONWARNING);
        return false;
    }
    return true;
}

void SettingsWindow::ShowAiProviderMenu() {
    FlushEdits();
    const auto& presets = ai::ProviderPresets();
    std::vector<menu::Item> items;
    for (size_t i = 0; i < presets.size(); ++i) {
        items.push_back({Utf8ToWide(presets[i].displayName), L"", ui::Icon::Globe,
                         kCmdAiProviderBase + static_cast<UINT>(i), true,
                         settings_.aiProvider == presets[i].id, false, false});
    }
    POINT point = {static_cast<LONG>(layout_.aiProviderField.X),
                   static_cast<LONG>(layout_.aiProviderField.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < kCmdAiProviderBase) return;
    const size_t index = command - kCmdAiProviderBase;
    if (index >= presets.size()) return;
    const ai::ProviderPreset& preset = presets[index];
    if (settings_.aiProvider == preset.id) return;

    // Switching providers replaces the endpoint and forgets the previous key:
    // a key issued for one service must never be sent to another endpoint.
    settings_.aiProvider = preset.id;
    settings_.aiEndpoint = preset.endpoint;
    settings_.aiApiKey.clear();
    modelList_.clear();
    modelListEndpoint_.clear();
    modelListApiKey_.clear();
    aiFetchStatus_ = AiFetchStatus::Idle;
    aiFetchDetail_.clear();
    loadingEdit_ = true;
    if (endpointEdit_ != nullptr) {
        SetWindowTextW(endpointEdit_, Utf8ToWide(settings_.aiEndpoint).c_str());
    }
    if (apiKeyEdit_ != nullptr) SetWindowTextW(apiKeyEdit_, L"");
    loadingEdit_ = false;
    SaveAndNotify();
    UpdateLayout();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ApplyModelChoice(ai::ModelRole role, const std::string& model) {
    if (!model.empty()) {
        const ai::ModelValidation validation = ai::ValidateModel(role, model);
        if (!validation.valid) {
            i18n::Str reason = i18n::Str::AiReasonNotChat;
            if (std::string(validation.reason) == "not-transcription") {
                reason = i18n::Str::AiReasonNotTranscription;
            } else if (std::string(validation.reason) == "not-tts") {
                reason = i18n::Str::AiReasonNotTts;
            }
            const std::wstring body = i18n::Format(
                i18n::Str::AiIncompatibleBody,
                {Utf8ToWide(model), i18n::Text(reason)});
            ui::dialog::Show(hwnd_, body.c_str(),
                             i18n::Text(i18n::Str::AiIncompatibleTitle),
                             MB_OK | MB_ICONWARNING);
            return;
        }
    }
    switch (role) {
        case ai::ModelRole::Summary: settings_.aiSummaryModel = model; break;
        case ai::ModelRole::Translation: settings_.aiTranslationModel = model; break;
        case ai::ModelRole::SpeechToText: settings_.aiSpeechToTextModel = model; break;
        case ai::ModelRole::TextToSpeech: settings_.aiTtsModel = model; break;
    }
    SaveAndNotify();
    UpdateLayout();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowModelMenu(ai::ModelRole role, const Gdiplus::RectF& field) {
    FlushEdits();
    if (!ModelListMatchesSettings()) {
        if (!modelList_.empty()) {
            modelList_.clear();
            modelListEndpoint_.clear();
            modelListApiKey_.clear();
            aiFetchStatus_ = AiFetchStatus::Stale;
        }
        FetchAiModels();
        return;
    }

    std::string current;
    switch (role) {
        case ai::ModelRole::Summary: current = settings_.aiSummaryModel; break;
        case ai::ModelRole::Translation: current = settings_.aiTranslationModel; break;
        case ai::ModelRole::SpeechToText: current = settings_.aiSpeechToTextModel; break;
        case ai::ModelRole::TextToSpeech: current = settings_.aiTtsModel; break;
    }
    std::vector<std::string> choices = ai::FilterModelsForRole(role, modelList_);
    if (!current.empty() &&
        std::find(choices.begin(), choices.end(), current) == choices.end()) {
        choices.insert(choices.begin(), current);
    }
    const bool clearOption =
        role == ai::ModelRole::Summary || role == ai::ModelRole::Translation;

    std::vector<menu::Item> items;
    if (clearOption) {
        const std::wstring clearLabel =
            i18n::Text(role == ai::ModelRole::Summary ? i18n::Str::AiSummaryNone
                                                      : i18n::Str::AiTranslationBing);
        items.push_back({clearLabel, L"", ui::Icon::None, kCmdAiModelBase, true,
                         current.empty(), false, false});
        if (!choices.empty()) {
            items.push_back({L"", L"", ui::Icon::None, 0, false, false, false, true});
        }
    }
    if (choices.empty()) {
        items.push_back({i18n::Text(i18n::Str::AiNoCompatibleModels), L"", ui::Icon::None,
                         0, false, false, false, false});
    } else {
        for (size_t i = 0; i < choices.size(); ++i) {
            const bool valid = ai::ValidateModel(role, choices[i]).valid;
            std::wstring right;
            if (!valid) right = i18n::Text(i18n::Str::AiIncompatibleTitle);
            items.push_back({Utf8ToWide(choices[i]), right, ui::Icon::None,
                             kCmdAiModelBase + 1 + static_cast<UINT>(i), true,
                             choices[i] == current, false, false});
        }
    }
    POINT point = {static_cast<LONG>(field.X), static_cast<LONG>(field.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command == 0) return;
    if (clearOption && command == kCmdAiModelBase) {
        ApplyModelChoice(role, "");
        return;
    }
    if (command <= kCmdAiModelBase) return;
    const UINT index = command - kCmdAiModelBase - 1;
    if (index < choices.size()) ApplyModelChoice(role, choices[index]);
}

void SettingsWindow::SetAiSource(bool speechToText, const std::string& source) {
    const std::string current =
        speechToText ? settings_.aiSpeechToTextSource : settings_.aiTtsSource;
    if (current == source) return;
    if (source == "local") {
        if (speechToText) {
            RefreshSpeechModelStatus();
            if (!speechModelReady_) {
                ui::dialog::Show(hwnd_, i18n::Text(i18n::Str::AiSttLocalMissing),
                                 i18n::Text(i18n::Str::AiSttLocalMissingTitle),
                                 MB_OK | MB_ICONWARNING);
                return;
            }
        } else {
            RefreshLocalTtsStatus();
            if (!ttsLocalReady_) {
                ui::dialog::Show(hwnd_, i18n::Text(i18n::Str::AiTtsLocalMissing),
                                 i18n::Text(i18n::Str::AiTtsLocalMissingTitle),
                                 MB_OK | MB_ICONWARNING);
                return;
            }
        }
    }
    if (speechToText) settings_.aiSpeechToTextSource = source;
    else settings_.aiTtsSource = source;
    SaveAndNotify();
    UpdateLayout();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::FetchAiModels() {
    if (modelFetch_ != nullptr) return;
    if (!EnsureAiFetchConfig()) return;
    SaveAndNotify();
    const std::string endpoint = ai::NormalizeEndpoint(settings_.aiEndpoint);
    const std::string apiKey = ai::EndpointConfigFromSettings(settings_).apiKey;
    auto state = std::make_shared<ModelFetchState>();
    state->endpoint = endpoint;
    state->apiKey = apiKey;
    modelFetch_ = state;
    aiFetchStatus_ = AiFetchStatus::Fetching;
    aiFetchDetail_.clear();
    InvalidateRect(hwnd_, nullptr, FALSE);

    const HWND hwnd = hwnd_;
    std::thread([state, endpoint, apiKey, hwnd] {
        ai::EndpointConfig config;
        config.endpoint = endpoint;
        config.apiKey = apiKey;
        const ai::ModelListResult result = ai::ListModels(config);
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->ok = result.ok;
            state->models = result.models;
            state->error = result.error;
            state->done = true;
        }
        if (hwnd != nullptr) {
            PostMessageW(hwnd, WM_APP_SETTINGS_MODELS, 0, 0);
        }
    }).detach();
}

void SettingsWindow::OnModelFetchComplete() {
    if (modelFetch_ == nullptr) return;
    ModelFetchState* state = modelFetch_.get();
    std::vector<std::string> models;
    std::wstring error;
    bool ok = false;
    std::string endpoint;
    std::string apiKey;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (!state->done) return;
        ok = state->ok;
        models = std::move(state->models);
        error = std::move(state->error);
        endpoint = state->endpoint;
        apiKey = state->apiKey;
    }
    modelFetch_.reset();
    FlushEdits();
    if (ai::NormalizeEndpoint(settings_.aiEndpoint) != endpoint ||
        ai::EndpointConfigFromSettings(settings_).apiKey != apiKey) {
        modelList_.clear();
        modelListEndpoint_.clear();
        modelListApiKey_.clear();
        aiFetchStatus_ = AiFetchStatus::Stale;
        aiFetchDetail_.clear();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (!ok) {
        modelList_.clear();
        modelListEndpoint_.clear();
        modelListApiKey_.clear();
        aiFetchStatus_ = AiFetchStatus::Failed;
        aiFetchDetail_ = error;
    } else {
        modelList_ = std::move(models);
        modelListEndpoint_ = endpoint;
        modelListApiKey_ = apiKey;
        aiFetchStatus_ = AiFetchStatus::Ok;
        if (modelList_.empty()) {
            aiFetchDetail_ = i18n::Text(i18n::Str::AiModelsEmpty);
        } else {
            aiFetchDetail_ = i18n::Format(
                i18n::Str::AiModelsFetched,
                {std::to_wstring(modelList_.size())});
        }
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::StartTtsPreview() {
    if (ttsPreview_ != nullptr) return;
    FlushEdits();
    RefreshLocalTtsStatus();
    const ai::Readiness readiness = ai::CheckTextToSpeech(settings_, ttsLocalReady_);
    if (readiness != ai::Readiness::Ready) {
        const bool localMissing = readiness == ai::Readiness::LocalEngineMissing;
        ui::dialog::Show(
            hwnd_, ReadinessMessage(ai::ModelRole::TextToSpeech, readiness).c_str(),
            i18n::Text(localMissing ? i18n::Str::AiTtsLocalMissingTitle
                                    : i18n::Str::AiCloudConfigInvalidTitle),
            MB_OK | MB_ICONWARNING);
        return;
    }
    auto state = std::make_shared<TtsPreviewState>();
    ttsPreview_ = state;
    aiTtsStatus_ = AiTtsStatus::Playing;
    aiTtsDetail_.clear();
    InvalidateRect(hwnd_, nullptr, FALSE);

    const std::string source = settings_.aiTtsSource;
    const std::string model = settings_.aiTtsModel;
    const ai::EndpointConfig config = ai::EndpointConfigFromSettings(settings_);
    const std::wstring sample = i18n::Text(i18n::Str::AiTtsSample);
    const HWND hwnd = hwnd_;
    std::thread([state, source, model, config, sample, hwnd] {
        bool ok = false;
        std::wstring error;
        if (source == "local") {
            ok = ai::SpeakLocalTts(sample, &error);
        } else {
            const ai::SpeechResult speech = ai::SynthesizeSpeech(config, model, sample);
            if (!speech.ok) {
                error = speech.error;
            } else if (PlaySoundW(reinterpret_cast<LPCWSTR>(speech.audio.data()), nullptr,
                                  SND_MEMORY | SND_SYNC | SND_NODEFAULT)) {
                ok = true;
            } else {
                error = L"PlaySound failed; the returned audio is not a playable WAV.";
            }
        }
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->ok = ok;
            state->error = std::move(error);
            state->done = true;
        }
        if (hwnd != nullptr) {
            PostMessageW(hwnd, WM_APP_SETTINGS_TTS, 0, 0);
        }
    }).detach();
}

void SettingsWindow::OnTtsPreviewComplete() {
    if (ttsPreview_ == nullptr) return;
    TtsPreviewState* state = ttsPreview_.get();
    bool ok = false;
    std::wstring error;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (!state->done) return;
        ok = state->ok;
        error = std::move(state->error);
    }
    ttsPreview_.reset();
    if (ok) {
        aiTtsStatus_ = AiTtsStatus::Ok;
        aiTtsDetail_.clear();
    } else {
        aiTtsStatus_ = AiTtsStatus::Failed;
        aiTtsDetail_ = error;
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowTranslationLanguageMenu() {
    const struct {
        const char* code;
        i18n::Str label;
    } options[] = {
        {"en", i18n::Str::TranslationLangEnglish},
        {"zh-Hans", i18n::Str::TranslationLangChinese},
        {"ja", i18n::Str::TranslationLangJapanese},
        {"ko", i18n::Str::TranslationLangKorean},
        {"fr", i18n::Str::TranslationLangFrench},
        {"de", i18n::Str::TranslationLangGerman},
        {"es", i18n::Str::TranslationLangSpanish},
        {"ru", i18n::Str::TranslationLangRussian},
    };
    int current = 0;
    std::vector<menu::Item> items;
    for (int i = 0; i < 8; ++i) {
        if (settings_.captionTranslationLanguage == options[i].code) current = i;
        items.push_back({i18n::Text(options[i].label), L"", ui::Icon::None,
                         kCmdTranslationLanguageBase + static_cast<UINT>(i), true,
                         current == i, false, false});
    }
    POINT point = {static_cast<LONG>(layout_.translationLanguageField.X),
                   static_cast<LONG>(layout_.translationLanguageField.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < kCmdTranslationLanguageBase) return;
    settings_.captionTranslationLanguage =
        options[command - kCmdTranslationLanguageBase].code;
    SaveAndNotify();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::ShowDeviceMenu(bool output) {
    RefreshAudioDevices();
    const auto& devices = output ? outputDevices_ : inputDevices_;
    const std::wstring& currentId =
        output ? settings_.audioOutputDeviceId : settings_.audioInputDeviceId;
    const std::wstring defaultName = output ? defaultOutputName_ : defaultInputName_;
    std::wstring defaultLabel = i18n::Text(i18n::Str::DefaultDevicePrefix);
    if (!defaultName.empty()) {
        defaultLabel = i18n::Format(i18n::Str::DefaultDeviceLabel, {defaultName});
    }
    const UINT base = output ? kCmdOutputDeviceBase : kCmdInputDeviceBase;
    std::vector<menu::Item> items;
    items.push_back({defaultLabel, L"", ui::Icon::None, base, true, currentId.empty(),
                     false, false});
    for (size_t i = 0; i < devices.size(); ++i) {
        items.push_back({devices[i].name, L"", ui::Icon::None,
                         base + static_cast<UINT>(i + 1), true,
                         devices[i].id == currentId, false, false});
    }
    if (devices.empty() && defaultName.empty()) {
        items.clear();
        items.push_back({i18n::Text(i18n::Str::AudioNoDevices), L"", ui::Icon::None, 0,
                         false, false, false, false});
    }
    const Gdiplus::RectF field = output ? layout_.audioDevice[0] : layout_.audioDevice[1];
    POINT point = {static_cast<LONG>(field.X), static_cast<LONG>(field.GetBottom())};
    ClientToScreen(hwnd_, &point);
    const UINT command =
        static_cast<UINT>(menu::Show(hwnd_, point, items, fonts_, false));
    if (command < base) return;
    const size_t index = command - base;
    std::wstring id;
    if (index > 0 && index <= devices.size()) id = devices[index - 1].id;
    if (output) settings_.audioOutputDeviceId = id;
    else settings_.audioInputDeviceId = id;
    SaveAndNotify();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::BrowseForFolder() {
    if (browseRunning_) return;
    browseRunning_ = true;
    const HWND owner = hwnd_;
    const std::wstring initial = settings_.outputDirectory;
    std::thread([owner, initial] {
        std::wstring picked;
        const HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        IFileDialog* dialog = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                       IID_PPV_ARGS(&dialog))) &&
            dialog != nullptr) {
            DWORD options = 0;
            dialog->GetOptions(&options);
            dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
            dialog->SetTitle(i18n::Text(i18n::Str::BrowseForFolder));
            if (!initial.empty()) {
                IShellItem* folder = nullptr;
                if (SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(), nullptr,
                                                          IID_PPV_ARGS(&folder))) &&
                    folder != nullptr) {
                    dialog->SetFolder(folder);
                    folder->Release();
                }
            }
            if (SUCCEEDED(dialog->Show(nullptr))) {
                IShellItem* item = nullptr;
                if (SUCCEEDED(dialog->GetResult(&item)) && item != nullptr) {
                    PWSTR path = nullptr;
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) &&
                        path != nullptr) {
                        picked.assign(path);
                        CoTaskMemFree(path);
                    }
                    item->Release();
                }
            }
            dialog->Release();
        }
        if (hrInit == S_OK || hrInit == S_FALSE) CoUninitialize();
        auto* payload = new std::wstring(std::move(picked));
        if (!PostMessageW(owner, WM_APP_SETTINGS_BROWSE, 0,
                          reinterpret_cast<LPARAM>(payload))) {
            delete payload;
        }
    }).detach();
}

void SettingsWindow::ShowDiagnostics() {
    DiagnosticsContext context;
    context.appVersion = VSR_APP_VERSION_W;
    context.osBuild = Application::OsBuildString();
    auto package = CreateDiagnosticsPackage(context);
    if (package) {
        const std::wstring body =
            i18n::Format(i18n::Str::DiagnosticsCreatedBody, {package.Value().wstring()});
        ui::dialog::Show(hwnd_, body.c_str(), i18n::Text(i18n::Str::DiagnosticsCreated),
                    MB_OK | MB_ICONINFORMATION);
    } else {
        const std::wstring body =
            i18n::Format(i18n::Str::DiagnosticsFailedBody, {LogDir().wstring()});
        ui::dialog::Show(hwnd_, body.c_str(), i18n::Text(i18n::Str::DiagnosticsFailed),
                    MB_OK | MB_ICONWARNING);
    }
}

void SettingsWindow::OpenLogs() {
    const std::wstring path = LogDir().wstring();
    ShellExecuteW(hwnd_, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

LRESULT CALLBACK SettingsWindow::WndProcThunk(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self != nullptr ? self->WndProc(hwnd, msg, wp, lp)
                           : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK SettingsWindow::EditSubclassProc(HWND hwnd, UINT msg, WPARAM wp,
                                                  LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
    (void)id;
    auto* self = reinterpret_cast<SettingsWindow*>(ref);
    if (self != nullptr && msg == WM_KEYDOWN) {
        const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (wp == VK_ESCAPE) {
            self->SaveAndNotify();
            PostMessageW(self->hwnd_, WM_CLOSE, 0, 0);
            return 0;
        }
        if (wp == VK_RETURN) {
            self->SaveAndNotify();
            SetFocus(self->hwnd_);
            return 0;
        }
        if (wp == VK_TAB) {
            self->SaveAndNotify();
            SetFocus(self->hwnd_);
            self->CycleFocus(shift);
            return 0;
        }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

LRESULT SettingsWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_NCCALCSIZE:
            return 0;
        case WM_NCACTIVATE:
            return TRUE;
        case WM_NCPAINT:
            return 0;
        case WM_NCHITTEST: {
            POINT screen = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            POINT client = screen;
            ScreenToClient(hwnd, &client);
            const int titleHeight = ui::Scale(44, dpi_);
            if (client.y >= 0 && client.y < titleHeight) {
                const int width = static_cast<int>(layout_.close.GetRight());
                if (client.x < width - ui::Scale(88, dpi_)) return HTCAPTION;
            }
            return HTCLIENT;
        }
        case WM_DPICHANGED: {
            auto* suggested = reinterpret_cast<RECT*>(lp);
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                         suggested->right - suggested->left,
                         suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            OnDpiChanged(HIWORD(wp));
            return 0;
        }
        case WM_SIZE:
            UpdateLayout();
            return 0;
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
        case WM_MOUSEMOVE: {
            if (!trackingMouse_) {
                TRACKMOUSEEVENT track = {};
                track.cbSize = sizeof(track);
                track.dwFlags = TME_LEAVE;
                track.hwndTrack = hwnd;
                TrackMouseEvent(&track);
                trackingMouse_ = true;
            }
            POINT point = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            SetHover(HitTest(point));
            SetCursor(LoadCursorW(nullptr, hover_ != Hit::None ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_MOUSELEAVE:
            trackingMouse_ = false;
            SetHover(Hit::None);
            return 0;
        case WM_LBUTTONDOWN: {
            SetFocus(hwnd);
            POINT point = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            const Hit hit = HitTest(point);
            if (hit != Hit::None) {
                pressed_ = hit;
                focus_ = hit;
                keyboardFocus_ = false;
                SetCapture(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else {
                focus_ = Hit::None;
                keyboardFocus_ = false;
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            // ReleaseCapture synchronously delivers WM_CAPTURECHANGED, which
            // clears pressed_; capture the value first.
            const Hit pressed = pressed_;
            pressed_ = Hit::None;
            if (GetCapture() == hwnd) ReleaseCapture();
            if (pressed == Hit::None) return 0;
            POINT point = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            const Hit hit = HitTest(point);
            if (hit == pressed) Activate(pressed);
            else InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_CAPTURECHANGED:
            pressed_ = Hit::None;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_KEYDOWN: {
            const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (wp == VK_TAB) {
                CycleFocus(shift);
                return 0;
            }
            if (wp == VK_ESCAPE) {
                if (focus_ != Hit::None) {
                    focus_ = Hit::None;
                    keyboardFocus_ = false;
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else {
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                }
                return 0;
            }
            if (wp == VK_RETURN || wp == VK_SPACE) {
                if (focus_ != Hit::None) Activate(focus_);
                return 0;
            }
            break;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            const int code = HIWORD(wp);
            const bool isEdit = id == kPathEditId || id == kEndpointEditId ||
                                id == kApiKeyEditId;
            if (isEdit && code == EN_CHANGE && !loadingEdit_) {
                FlushEdits();
                if (id != kPathEditId && !modelList_.empty() &&
                    !ModelListMatchesSettings()) {
                    aiFetchStatus_ = AiFetchStatus::Stale;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }
            if (isEdit && code == EN_KILLFOCUS) {
                SaveAndNotify();
                return 0;
            }
            break;
        }
        case WM_CTLCOLOREDIT: {
            // The path edit is a native control over a hand-drawn field; keep
            // its colors on the active palette (and follow theme switches,
            // because the brush is re-created whenever the surface changes).
            HDC dc = reinterpret_cast<HDC>(wp);
            const COLORREF surface = ui::colors::Surface().ToCOLORREF();
            if (editBrush_ == nullptr || editBrushColor_ != surface) {
                if (editBrush_ != nullptr) DeleteObject(editBrush_);
                editBrush_ = CreateSolidBrush(surface);
                editBrushColor_ = surface;
            }
            SetTextColor(dc, ui::colors::Text().ToCOLORREF());
            SetBkColor(dc, surface);
            return reinterpret_cast<LRESULT>(editBrush_);
        }
        case WM_MEASUREITEM:
            if (menu::HandleMeasureItem(reinterpret_cast<MEASUREITEMSTRUCT*>(lp), fonts_)) {
                return TRUE;
            }
            break;
        case WM_DRAWITEM:
            if (menu::HandleDrawItem(reinterpret_cast<DRAWITEMSTRUCT*>(lp), fonts_)) {
                return TRUE;
            }
            break;
        case WM_APP_SETTINGS_BROWSE: {
            browseRunning_ = false;
            auto* picked = reinterpret_cast<std::wstring*>(lp);
            if (picked != nullptr) {
                if (!picked->empty()) {
                    settings_.outputDirectory = *picked;
                    loadingEdit_ = true;
                    SetWindowTextW(pathEdit_, picked->c_str());
                    loadingEdit_ = false;
                    SaveAndNotify();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                delete picked;
            }
            return 0;
        }
        case WM_APP_SETTINGS_MODELS:
            OnModelFetchComplete();
            return 0;
        case WM_APP_SETTINGS_TTS:
            OnTtsPreviewComplete();
            return 0;
        case WM_CLOSE:
            SaveAndNotify();
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            hwnd_ = nullptr;
            pathEdit_ = nullptr;
            endpointEdit_ = nullptr;
            apiKeyEdit_ = nullptr;
            EnableWindow(owner_, TRUE);
            if (owner_ != nullptr && IsWindow(owner_)) SetForegroundWindow(owner_);
            if (onChanged_) onChanged_();
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void SettingsWindow::Paint(HDC targetDc) {
    RECT rc = {};
    GetClientRect(hwnd_, &rc);
    const int width = rc.right - rc.left;
    const int height = rc.bottom - rc.top;
    if (width <= 0 || height <= 0) return;
    if (memDc_ == nullptr || memWidth_ != width || memHeight_ != height) {
        if (memDc_ != nullptr) {
            DeleteDC(memDc_);
            memDc_ = nullptr;
        }
        if (memBmp_ != nullptr) {
            DeleteObject(memBmp_);
            memBmp_ = nullptr;
        }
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
        Draw(graphics, width, height);
    }
    HDC dc = targetDc != nullptr ? targetDc : GetDC(hwnd_);
    BitBlt(dc, 0, 0, width, height, memDc_, 0, 0, SRCCOPY);
    if (targetDc == nullptr) ReleaseDC(hwnd_, dc);
}

void SettingsWindow::Draw(Gdiplus::Graphics& graphics, int width, int height) {
    ui::FillRect(graphics, Gdiplus::RectF(0, 0, static_cast<float>(width),
                                           static_cast<float>(height)),
                 ui::colors::Window());
    DrawTitleBar(graphics);
    DrawNav(graphics);
    if (page_ == Page::General) DrawGeneral(graphics);
    else if (page_ == Page::Audio) DrawAudio(graphics);
    else if (page_ == Page::Recording) DrawRecording(graphics);
    else if (page_ == Page::Captions) DrawCaptions(graphics);
    else if (page_ == Page::Ai) DrawAi(graphics);
    else DrawAbout(graphics);

    if (keyboardFocus_ && focus_ != Hit::None) {
        for (const HitTarget& hit : hits_) {
            if (hit.id == focus_) {
                ui::StrokeRoundRect(graphics, Gdiplus::RectF(hit.rect.X - 2, hit.rect.Y - 2,
                                                             hit.rect.Width + 4,
                                                             hit.rect.Height + 4),
                                    6.0f, ui::colors::Primary(), 2.0f);
                break;
            }
        }
    }
}

void SettingsWindow::DrawTitleBar(Gdiplus::Graphics& graphics) {
    RECT rc = {};
    GetClientRect(hwnd_, &rc);
    const auto S = [&](float value) { return ui::ScaleF(value, dpi_); };
    ui::FillRect(graphics, layout_.titleBar, ui::colors::TitleBar());
    ui::DrawLine(graphics, 0, layout_.titleBar.GetBottom() - 0.5f,
                 static_cast<float>(rc.right), layout_.titleBar.GetBottom() - 0.5f,
                 ui::colors::Divider(), 1.0f);
    ui::DrawLogo(graphics, layout_.logo, S(5));
    ui::DrawText(graphics, fonts_,
                 std::wstring(i18n::Text(i18n::Str::AppName)) + L" - " +
                     i18n::Text(i18n::Str::SettingsTitle),
                 layout_.title, ui::FontRole::Title, ui::colors::Text(), ui::Align::Near,
                 ui::VAlign::Center, true);

    auto caption = [&](const Gdiplus::RectF& rect, ui::Icon icon, Hit id, bool danger) {
        const bool hover = hover_ == id;
        if (hover || pressed_ == id) {
            ui::FillRoundRect(graphics,
                              Gdiplus::RectF(rect.X + S(4), rect.Y + S(8),
                                             rect.Width - S(8), rect.Height - S(16)),
                              S(6), danger ? ui::colors::Danger() : ui::colors::HoverTint());
        }
        const Gdiplus::Color color =
            danger && hover ? ui::colors::White() : ui::colors::TextSecondary();
        ui::DrawIcon(graphics, icon,
                     Gdiplus::RectF(rect.X + (rect.Width - S(14)) / 2,
                                    rect.Y + (rect.Height - S(14)) / 2, S(14), S(14)),
                     color, S(1.3f));
    };
    caption(layout_.minimize, ui::Icon::Minimize, Hit::MinimizeButton, false);
    caption(layout_.close, ui::Icon::Close, Hit::CloseButton, true);
}

void SettingsWindow::DrawNav(Gdiplus::Graphics& graphics) {
    const auto S = [&](float value) { return ui::ScaleF(value, dpi_); };
    const struct {
        const wchar_t* label;
        ui::Icon icon;
        Page page;
        Hit hit;
    } items[] = {
        {i18n::Text(i18n::Str::NavGeneral), ui::Icon::Gear, Page::General, Hit::NavGeneral},
        {i18n::Text(i18n::Str::NavAudio), ui::Icon::Speaker, Page::Audio, Hit::NavAudio},
        {i18n::Text(i18n::Str::NavRecording), ui::Icon::Video, Page::Recording,
         Hit::NavRecording},
        {i18n::Text(i18n::Str::NavCaptions), ui::Icon::File, Page::Captions,
         Hit::NavCaptions},
        {i18n::Text(i18n::Str::NavAi), ui::Icon::Globe, Page::Ai, Hit::NavAi},
        {i18n::Text(i18n::Str::NavAbout), ui::Icon::Info, Page::About, Hit::NavAbout}};
    for (int i = 0; i < 6; ++i) {
        const Gdiplus::RectF rect = layout_.nav[i];
        const bool selected = page_ == items[i].page;
        if (selected) {
            ui::FillRoundRect(graphics, rect, S(8), ui::colors::PrimarySoft());
        } else if (hover_ == items[i].hit) {
            ui::FillRoundRect(graphics, rect, S(8), ui::colors::HoverTint());
        }
        const float iconSize = S(17);
        ui::DrawIcon(graphics, items[i].icon,
                     Gdiplus::RectF(rect.X + S(12), rect.Y + (rect.Height - iconSize) / 2.0f,
                                    iconSize, iconSize),
                     selected ? ui::colors::Primary() : ui::colors::TextSecondary(), S(1.4f));
        ui::DrawText(graphics, fonts_, items[i].label,
                     Gdiplus::RectF(rect.X + S(40), rect.Y, rect.Width - S(48),
                                    rect.Height),
                     ui::FontRole::BodyStrong,
                     selected ? ui::colors::Primary() : ui::colors::Text(),
                     ui::Align::Near, ui::VAlign::Center, false);
    }
}

void SettingsWindow::DrawField(Gdiplus::Graphics& graphics, const Gdiplus::RectF& rect,
                               const std::wstring& text, bool hover, bool chevron) {
    const auto S = [&](float value) { return ui::ScaleF(value, dpi_); };
    ui::FillRoundRectWithBorder(graphics, rect, S(6), ui::colors::Surface(),
                                hover ? ui::colors::Primary() : ui::colors::Border());
    ui::DrawText(graphics, fonts_, text,
                 Gdiplus::RectF(rect.X + S(10), rect.Y,
                                rect.Width - S(chevron ? 34.0f : 20.0f), rect.Height),
                 ui::FontRole::Small, ui::colors::Text(), ui::Align::Near,
                 ui::VAlign::Center, true);
    if (chevron) {
        ui::DrawIcon(graphics, ui::Icon::ChevronDown,
                     Gdiplus::RectF(rect.GetRight() - S(22),
                                    rect.Y + (rect.Height - S(12)) / 2.0f, S(12), S(12)),
                     ui::colors::TextSecondary(), S(1.3f));
    }
}

void SettingsWindow::DrawCheckRow(Gdiplus::Graphics& graphics, const Gdiplus::RectF& box,
                                  const Gdiplus::RectF& label, const std::wstring& text,
                                  bool checked, Hit id, bool enabled) {
    ui::DrawCheckBox(graphics, box, checked, enabled, hover_ == id, dpi_);
    ui::DrawText(graphics, fonts_, text, label, ui::FontRole::Body, ui::colors::Text(),
                 ui::Align::Near, ui::VAlign::Center, false);
}

void SettingsWindow::DrawToggleRow(Gdiplus::Graphics& graphics, const Gdiplus::RectF& card,
                                   const Gdiplus::RectF& title,
                                   const Gdiplus::RectF& toggle,
                                   const std::wstring& label, bool on, Hit id) {
    const auto S = [&](float value) { return ui::ScaleF(value, dpi_); };
    ui::FillRoundRectWithBorder(graphics, card, S(10), ui::colors::Surface(),
                                ui::colors::Border());
    ui::DrawText(graphics, fonts_, label, title, ui::FontRole::BodyStrong,
                 ui::colors::Text(), ui::Align::Near, ui::VAlign::Center, true);
    ui::DrawToggleSwitch(graphics, toggle, on, true, hover_ == id, dpi_);
}

void SettingsWindow::DrawGeneral(Gdiplus::Graphics& graphics) {
    const auto S = [&](float value) { return ui::ScaleF(value, dpi_); };
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::SaveLocationLabel),
                 layout_.saveLabel, ui::FontRole::BodyStrong, ui::colors::Text(),
                 ui::Align::Near, ui::VAlign::Center, false);
    DrawField(graphics, layout_.saveField, settings_.outputDirectory,
              hover_ == Hit::Browse, false);
    ui::DrawButton(graphics, fonts_, layout_.browse,
                   i18n::Text(i18n::Str::BrowseEllipsis), ui::ButtonStyle::Secondary,
                   hover_ == Hit::Browse, pressed_ == Hit::Browse, true);

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::FileNameFormat),
                 layout_.fileNameLabel, ui::FontRole::BodyStrong, ui::colors::Text(),
                 ui::Align::Near, ui::VAlign::Center, false);
    DrawField(graphics, layout_.fileNameField, L"Recording_yyyyMMdd_HHmmss.mp4", false,
              false);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::FileNameFormatNote),
                 layout_.fileNameNote, ui::FontRole::Small, ui::colors::TextSecondary(),
                 ui::Align::Near, ui::VAlign::Center, true);

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AfterRecording),
                 layout_.afterLabel, ui::FontRole::BodyStrong, ui::colors::Text(),
                 ui::Align::Near, ui::VAlign::Center, false);
    DrawCheckRow(graphics, layout_.notificationBox, layout_.notificationLabel,
                 i18n::Text(i18n::Str::ShowCompletionNotification),
                 settings_.showCompletionNotification, Hit::Notification);
    DrawCheckRow(graphics, layout_.autoOpenBox, layout_.autoOpenLabel,
                 i18n::Text(i18n::Str::AutoOpenOutputFolder),
                 settings_.autoOpenOutputFolder, Hit::AutoOpen);
    DrawCheckRow(graphics, layout_.trayBox, layout_.trayLabel,
                 i18n::Text(i18n::Str::MinimizeToTray), settings_.minimizeToTray,
                 Hit::MinimizeTray);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::MinimizeToTrayNote),
                 layout_.trayNote, ui::FontRole::Small, ui::colors::TextSecondary(),
                 ui::Align::Near, ui::VAlign::Center, true);
    DrawCheckRow(graphics, layout_.autoUpdateBox, layout_.autoUpdateLabel,
                 i18n::Text(i18n::Str::SettingsAutoUpdate),
                 settings_.autoCheckUpdates, Hit::AutoUpdate);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::SettingsAutoUpdateNote),
                 layout_.autoUpdateNote, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, true);

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::InterfaceLanguage),
                 layout_.languageLabel, ui::FontRole::BodyStrong, ui::colors::Text(),
                 ui::Align::Near, ui::VAlign::Center, false);
    std::wstring languageLabel;
    if (settings_.uiLanguage == "zh-CN") languageLabel = i18n::Text(i18n::Str::LanguageChinese);
    else if (settings_.uiLanguage == "en-US") languageLabel = i18n::Text(i18n::Str::LanguageEnglish);
    else languageLabel = i18n::Text(i18n::Str::LanguageSystem);
    DrawField(graphics, layout_.languageField, languageLabel, hover_ == Hit::Language);

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::SettingsTheme),
                 layout_.themeLabel, ui::FontRole::BodyStrong, ui::colors::Text(),
                 ui::Align::Near, ui::VAlign::Center, false);
    const ui::ThemeMode themeMode = ui::theme::ModeFromString(settings_.uiTheme);
    std::wstring themeLabel = i18n::Text(i18n::Str::ThemeSystem);
    if (themeMode == ui::ThemeMode::Light) themeLabel = i18n::Text(i18n::Str::ThemeLight);
    else if (themeMode == ui::ThemeMode::Dark) themeLabel = i18n::Text(i18n::Str::ThemeDark);
    DrawField(graphics, layout_.themeField, themeLabel, hover_ == Hit::Theme);
    (void)S;
}

void SettingsWindow::DrawAudio(Gdiplus::Graphics& graphics) {
    ui::DrawTextWrapped(graphics, fonts_, i18n::Text(i18n::Str::AudioSettingsHint),
                        layout_.audioHint, ui::FontRole::Small,
                        ui::colors::TextSecondary(), ui::Align::Near);
    for (int i = 0; i < 2; ++i) {
        const bool output = i == 0;
        DrawToggleRow(graphics, layout_.audioCard[i], layout_.audioTitle[i],
                      layout_.audioToggle[i],
                      i18n::Text(output ? i18n::Str::AudioSystemDefault
                                        : i18n::Str::AudioMicDefault),
                      output ? settings_.recordSystemAudio : settings_.recordMicrophone,
                      output ? Hit::SystemAudio : Hit::Mic);
        DrawField(graphics, layout_.audioDevice[i], DeviceLabel(output),
                  hover_ == (output ? Hit::OutputDevice : Hit::InputDevice));
    }
    const Gdiplus::RectF hint(layout_.audioCard[1].X, layout_.audioCard[1].GetBottom() + 12,
                              layout_.audioCard[1].Width, 50);
    ui::DrawTextWrapped(graphics, fonts_, i18n::Text(i18n::Str::AudioDeviceHint), hint,
                        ui::FontRole::Small, ui::colors::TextSecondary(),
                        ui::Align::Near);
}

void SettingsWindow::DrawRecording(Gdiplus::Graphics& graphics) {
    ui::DrawTextWrapped(graphics, fonts_, i18n::Text(i18n::Str::RecordingSettingsHint),
                        layout_.recordingHint, ui::FontRole::Small,
                        ui::colors::TextSecondary(), ui::Align::Near);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::Quality), layout_.qualityLabel,
                 ui::FontRole::BodyStrong, ui::colors::Text(), ui::Align::Near,
                 ui::VAlign::Center, false);
    std::wstring quality = i18n::Text(i18n::Str::QualityStandard);
    if (settings_.preset == QualityPresetName::Low) quality = i18n::Text(i18n::Str::QualityLow);
    else if (settings_.preset == QualityPresetName::High) quality = i18n::Text(i18n::Str::QualityHigh);
    DrawField(graphics, layout_.qualityField, quality, hover_ == Hit::Quality);

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::Encoder), layout_.encoderLabel,
                 ui::FontRole::BodyStrong, ui::colors::Text(), ui::Align::Near,
                 ui::VAlign::Center, false);
    std::wstring encoder = i18n::Text(i18n::Str::EncoderAuto);
    if (settings_.encoderPreference == "hardware") encoder = i18n::Text(i18n::Str::EncoderHardware);
    else if (settings_.encoderPreference == "software") encoder = i18n::Text(i18n::Str::EncoderSoftware);
    DrawField(graphics, layout_.encoderField, encoder, hover_ == Hit::Encoder);

    DrawCheckRow(graphics, layout_.cursorBox, layout_.cursorLabel,
                 i18n::Text(i18n::Str::CaptureCursor), settings_.captureCursor,
                 Hit::Cursor);
    DrawCheckRow(graphics, layout_.previewBox, layout_.previewLabel,
                 i18n::Text(i18n::Str::PreviewDefault), settings_.showPreview,
                 Hit::Preview);
}

void SettingsWindow::DrawCaptions(Gdiplus::Graphics& graphics) {
    ui::DrawTextWrapped(graphics, fonts_,
                        i18n::Text(i18n::Str::SettingsCaptionsHint),
                        layout_.captionsHint, ui::FontRole::Small,
                        ui::colors::TextSecondary(), ui::Align::Near);

    DrawCheckRow(graphics, layout_.transcriptBox, layout_.transcriptLabel,
                 i18n::Text(i18n::Str::SettingsTranscript),
                 settings_.generateTranscript, Hit::Transcript);
    const std::wstring transcriptNote =
        speechModelReady_
            ? std::wstring(i18n::Text(i18n::Str::SettingsTranscriptNoteReady))
            : std::wstring(i18n::Text(i18n::Str::SettingsTranscriptNoteMissing)) + L" " +
                  speechModelDirectory_;
    ui::DrawText(graphics, fonts_, transcriptNote, layout_.transcriptNote,
                 ui::FontRole::Small, ui::colors::TextSecondary(), ui::Align::Near,
                 ui::VAlign::Center, true);
    if (!speechModelReady_) {
        ui::DrawButton(graphics, fonts_, layout_.modelDownloadButton,
                       i18n::Text(i18n::Str::SettingsModelDownload),
                       ui::ButtonStyle::Secondary, hover_ == Hit::DownloadModel,
                       pressed_ == Hit::DownloadModel, true);
    }
    DrawCheckRow(graphics, layout_.liveCaptionBox, layout_.liveCaptionLabel,
                 i18n::Text(i18n::Str::SettingsLiveCaptions),
                 settings_.showLiveCaptions, Hit::LiveCaptions,
                 settings_.generateTranscript);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::SettingsLiveCaptionsNote),
                 layout_.liveCaptionNote, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, true);

    DrawCheckRow(graphics, layout_.postTranscriptBox, layout_.postTranscriptLabel,
                 i18n::Text(i18n::Str::SettingsPostTranscript),
                 settings_.generateTranscriptAfterRecording, Hit::PostTranscript);
    // The option is on by default, so a machine without a working speech-to-text
    // backend needs to see why no subtitles will appear instead of a silently
    // inert checkbox.
    const ai::Readiness sttReadiness = ai::CheckSpeechToText(settings_, speechModelReady_);
    const bool postModelMissing =
        settings_.generateTranscriptAfterRecording && sttReadiness != ai::Readiness::Ready;
    const i18n::Str postNote =
        !postModelMissing ? i18n::Str::SettingsPostTranscriptNote
                          : (ai::IsCloudSpeechToText(settings_)
                                 ? i18n::Str::SettingsPostTranscriptNoStt
                                 : i18n::Str::SettingsPostTranscriptNoModel);
    ui::DrawText(graphics, fonts_, i18n::Text(postNote),
                 layout_.postTranscriptNote, ui::FontRole::Small,
                 postModelMissing ? ui::colors::WarningText()
                                  : ui::colors::TextSecondary(),
                 ui::Align::Near, ui::VAlign::Center, true);

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::SettingsCaptionStyle),
                 layout_.captionStyleLabel, ui::FontRole::BodyStrong, ui::colors::Text(),
                 ui::Align::Near, ui::VAlign::Center, false);

    std::wstring fontLabel = i18n::Text(i18n::Str::CaptionFontYahei);
    if (settings_.captionFont == "segoe") fontLabel = i18n::Text(i18n::Str::CaptionFontSegoe);
    else if (settings_.captionFont == "simsun") fontLabel = i18n::Text(i18n::Str::CaptionFontSimSun);
    else if (settings_.captionFont == "arial") fontLabel = i18n::Text(i18n::Str::CaptionFontArial);
    std::wstring sizeLabel = std::to_wstring(settings_.captionFontSize) + L" px";
    std::wstring colorLabel = i18n::Text(i18n::Str::CaptionColorAuto);
    if (settings_.captionColor == "white") colorLabel = i18n::Text(i18n::Str::CaptionColorWhite);
    else if (settings_.captionColor == "yellow") colorLabel = i18n::Text(i18n::Str::CaptionColorYellow);
    else if (settings_.captionColor == "blue") colorLabel = i18n::Text(i18n::Str::CaptionColorBlue);
    else if (settings_.captionColor == "green") colorLabel = i18n::Text(i18n::Str::CaptionColorGreen);
    else if (settings_.captionColor == "orange") colorLabel = i18n::Text(i18n::Str::CaptionColorOrange);
    std::wstring positionLabel = i18n::Text(i18n::Str::CaptionPositionBottomCenter);
    if (settings_.captionPosition == "top-center") positionLabel = i18n::Text(i18n::Str::CaptionPositionTopCenter);
    else if (settings_.captionPosition == "bottom-left") positionLabel = i18n::Text(i18n::Str::CaptionPositionBottomLeft);
    else if (settings_.captionPosition == "bottom-right") positionLabel = i18n::Text(i18n::Str::CaptionPositionBottomRight);

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::CaptionFontLabel),
                 layout_.captionFontLabel, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, false);
    DrawField(graphics, layout_.captionFontField, fontLabel,
              hover_ == Hit::CaptionFont);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::CaptionSizeLabel),
                 layout_.captionSizeLabel, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, false);
    DrawField(graphics, layout_.captionSizeField, sizeLabel,
              hover_ == Hit::CaptionSize);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::CaptionColorLabel),
                 layout_.captionColorLabel, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, false);
    DrawField(graphics, layout_.captionColorField, colorLabel,
              hover_ == Hit::CaptionColor);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::CaptionPositionLabel),
                 layout_.captionPositionLabel, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, false);
    DrawField(graphics, layout_.captionPositionField, positionLabel,
              hover_ == Hit::CaptionPosition);

    DrawCheckRow(graphics, layout_.translationBox, layout_.translationLabel,
                 i18n::Text(i18n::Str::SettingsTranslation),
                 settings_.translateCaptions, Hit::Translation,
                 settings_.generateTranscript && settings_.showLiveCaptions);
    std::wstring translationLanguage = i18n::Text(i18n::Str::TranslationLangEnglish);
    if (settings_.captionTranslationLanguage == "zh-Hans") {
        translationLanguage = i18n::Text(i18n::Str::TranslationLangChinese);
    } else if (settings_.captionTranslationLanguage == "ja") {
        translationLanguage = i18n::Text(i18n::Str::TranslationLangJapanese);
    } else if (settings_.captionTranslationLanguage == "ko") {
        translationLanguage = i18n::Text(i18n::Str::TranslationLangKorean);
    } else if (settings_.captionTranslationLanguage == "fr") {
        translationLanguage = i18n::Text(i18n::Str::TranslationLangFrench);
    } else if (settings_.captionTranslationLanguage == "de") {
        translationLanguage = i18n::Text(i18n::Str::TranslationLangGerman);
    } else if (settings_.captionTranslationLanguage == "es") {
        translationLanguage = i18n::Text(i18n::Str::TranslationLangSpanish);
    } else if (settings_.captionTranslationLanguage == "ru") {
        translationLanguage = i18n::Text(i18n::Str::TranslationLangRussian);
    }
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::SettingsTranslationLanguage),
                 layout_.translationLanguageLabel, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center,
                 false);
    DrawField(graphics, layout_.translationLanguageField, translationLanguage,
              hover_ == Hit::TranslationLanguage);
    ui::DrawTextWrapped(graphics, fonts_,
                        i18n::Text(i18n::Str::SettingsTranslationNote),
                        layout_.translationNote, ui::FontRole::Small,
                        ui::colors::TextSecondary(), ui::Align::Near);
}

void SettingsWindow::DrawAi(Gdiplus::Graphics& graphics) {
    const auto S = [&](float value) { return ui::ScaleF(value, dpi_); };
    ui::DrawTextWrapped(graphics, fonts_, i18n::Text(i18n::Str::SettingsAiHint),
                        layout_.aiHint, ui::FontRole::Small,
                        ui::colors::TextSecondary(), ui::Align::Near);

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AiProviderLabel),
                 layout_.aiProviderLabel, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, false);
    const ai::ProviderPreset* preset = ai::FindProvider(settings_.aiProvider);
    const std::wstring providerLabel =
        preset != nullptr ? Utf8ToWide(preset->displayName)
                          : Utf8ToWide(settings_.aiProvider);
    DrawField(graphics, layout_.aiProviderField, providerLabel, hover_ == Hit::AiProvider);

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AiEndpointLabel),
                 layout_.aiEndpointLabel, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, false);
    ui::FillRoundRectWithBorder(graphics, layout_.aiEndpointField, S(6),
                                ui::colors::Surface(), ui::colors::Border());

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AiApiKeyLabel),
                 layout_.aiApiKeyLabel, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, false);
    ui::FillRoundRectWithBorder(graphics, layout_.aiApiKeyField, S(6),
                                ui::colors::Surface(), ui::colors::Border());
    ui::DrawButton(graphics, fonts_, layout_.aiFetchButton,
                   i18n::Text(i18n::Str::AiFetchModels), ui::ButtonStyle::Secondary,
                   hover_ == Hit::AiFetchModels, pressed_ == Hit::AiFetchModels,
                   modelFetch_ == nullptr, ui::Icon::Refresh);

    std::wstring statusText;
    Gdiplus::Color statusColor = ui::colors::TextSecondary();
    switch (aiFetchStatus_) {
        case AiFetchStatus::Idle:
            break;
        case AiFetchStatus::Fetching:
            statusText = i18n::Text(i18n::Str::AiFetchingModels);
            break;
        case AiFetchStatus::Ok:
            statusText = aiFetchDetail_;
            statusColor = ui::colors::Success();
            break;
        case AiFetchStatus::Failed:
            statusText = i18n::Format(i18n::Str::AiModelsFetchFailed, {aiFetchDetail_});
            statusColor = ui::colors::DangerText();
            break;
        case AiFetchStatus::Stale:
            statusText = i18n::Text(i18n::Str::AiModelsStale);
            statusColor = ui::colors::WarningText();
            break;
    }
    if (!statusText.empty()) {
        ui::DrawText(graphics, fonts_, statusText, layout_.aiStatus, ui::FontRole::Small,
                     statusColor, ui::Align::Near, ui::VAlign::Center, true);
    }

    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AiSectionModels),
                 layout_.aiSectionModels, ui::FontRole::BodyStrong,
                 ui::colors::Text(), ui::Align::Near, ui::VAlign::Center, false);

    auto drawSelect = [&](const Gdiplus::RectF& rect, const std::wstring& text, Hit id,
                          bool enabled) {
        if (enabled) {
            DrawField(graphics, rect, text, hover_ == id, true);
        } else {
            ui::FillRoundRectWithBorder(graphics, rect, S(6), ui::colors::SurfaceMuted(),
                                        ui::colors::Border());
            ui::DrawText(graphics, fonts_, text,
                         Gdiplus::RectF(rect.X + S(10), rect.Y, rect.Width - S(20),
                                        rect.Height),
                         ui::FontRole::Small, ui::colors::TextTertiary(), ui::Align::Near,
                         ui::VAlign::Center, true);
        }
    };
    auto drawSegment = [&](const Gdiplus::RectF& rect, const std::wstring& label,
                           bool selected, Hit id) {
        if (selected) {
            ui::FillRoundRectWithBorder(graphics, rect, S(6), ui::colors::PrimarySoft(),
                                        ui::colors::Primary(), 1.0f);
        } else {
            ui::FillRoundRectWithBorder(
                graphics, rect, S(6),
                hover_ == id ? ui::colors::ControlHover() : ui::colors::Surface(),
                ui::colors::Border());
        }
        ui::DrawText(graphics, fonts_, label, rect, ui::FontRole::Small,
                     selected ? ui::colors::Primary() : ui::colors::Text(),
                     ui::Align::Center, ui::VAlign::Center, false);
    };
    auto drawNote = [&](const Gdiplus::RectF& rect, const std::wstring& text,
                        const Gdiplus::Color& color) {
        ui::DrawTextWrapped(graphics, fonts_, text, rect, ui::FontRole::Small, color,
                            ui::Align::Near);
    };

    // Meeting summary model.
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AiSummaryLabel),
                 layout_.aiSummaryLabel, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, false);
    drawSelect(layout_.aiSummaryField,
               settings_.aiSummaryModel.empty()
                   ? std::wstring(i18n::Text(i18n::Str::AiSummaryNone))
                   : Utf8ToWide(settings_.aiSummaryModel),
               Hit::AiSummaryModel, true);
    {
        const ai::Readiness readiness =
            ai::CheckChatModel(settings_, ai::ModelRole::Summary, settings_.aiSummaryModel);
        std::wstring note = i18n::Text(i18n::Str::AiSummaryNote);
        Gdiplus::Color color = ui::colors::TextSecondary();
        if (readiness == ai::Readiness::Ready) {
            note = i18n::Text(i18n::Str::AiSummaryReady);
            color = ui::colors::Success();
        } else if (readiness != ai::Readiness::Disabled) {
            note = ReadinessMessage(ai::ModelRole::Summary, readiness);
            color = ui::colors::DangerText();
        }
        drawNote(layout_.aiSummaryNote, note, color);
    }

    // Caption translation model (empty = free Bing).
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AiTranslationLabel),
                 layout_.aiTranslationLabel, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, false);
    drawSelect(layout_.aiTranslationField,
               settings_.aiTranslationModel.empty()
                   ? std::wstring(i18n::Text(i18n::Str::AiTranslationBing))
                   : Utf8ToWide(settings_.aiTranslationModel),
               Hit::AiTranslationModel, true);
    {
        const ai::Readiness readiness = ai::CheckChatModel(
            settings_, ai::ModelRole::Translation, settings_.aiTranslationModel);
        std::wstring note = i18n::Text(i18n::Str::AiTranslationNote);
        Gdiplus::Color color = ui::colors::TextSecondary();
        if (readiness == ai::Readiness::Ready) {
            note = i18n::Text(i18n::Str::AiTranslationReady);
            color = ui::colors::Success();
        } else if (readiness != ai::Readiness::Disabled) {
            note = ReadinessMessage(ai::ModelRole::Translation, readiness);
            color = ui::colors::DangerText();
        }
        drawNote(layout_.aiTranslationNote, note, color);
    }

    // Speech to text: local SenseVoice or cloud transcription model.
    const bool sttCloud = ai::IsCloudSpeechToText(settings_);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AiSttLabel), layout_.aiSttLabel,
                 ui::FontRole::Small, ui::colors::TextSecondary(), ui::Align::Near,
                 ui::VAlign::Center, false);
    drawSegment(layout_.aiSttLocal, i18n::Text(i18n::Str::AiSourceLocal), !sttCloud,
                Hit::AiSttLocal);
    drawSegment(layout_.aiSttCloud, i18n::Text(i18n::Str::AiSourceCloud), sttCloud,
                Hit::AiSttCloud);
    drawSelect(layout_.aiSttModel,
               sttCloud ? (settings_.aiSpeechToTextModel.empty()
                               ? std::wstring(i18n::Text(i18n::Str::AiNotSelected))
                               : Utf8ToWide(settings_.aiSpeechToTextModel))
                        : std::wstring(L"SenseVoiceSmall int8"),
               Hit::AiSttModel, sttCloud);
    {
        const ai::Readiness readiness = ai::CheckSpeechToText(settings_, speechModelReady_);
        std::wstring note;
        Gdiplus::Color color = ui::colors::TextSecondary();
        if (readiness != ai::Readiness::Ready) {
            note = ReadinessMessage(ai::ModelRole::SpeechToText, readiness);
            color = ui::colors::DangerText();
        } else if (sttCloud) {
            note = i18n::Text(i18n::Str::AiSttCloudReady);
            color = ui::colors::Success();
        } else {
            note = i18n::Text(i18n::Str::AiSttLocalReady);
        }
        drawNote(layout_.aiSttNote, note, color);
    }

    // Text to speech: local Windows SAPI or cloud speech model.
    const bool ttsCloud = ai::IsCloudTts(settings_);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AiTtsLabel), layout_.aiTtsLabel,
                 ui::FontRole::Small, ui::colors::TextSecondary(), ui::Align::Near,
                 ui::VAlign::Center, false);
    drawSegment(layout_.aiTtsLocal, i18n::Text(i18n::Str::AiSourceLocal), !ttsCloud,
                Hit::AiTtsLocal);
    drawSegment(layout_.aiTtsCloud, i18n::Text(i18n::Str::AiSourceCloud), ttsCloud,
                Hit::AiTtsCloud);
    drawSelect(layout_.aiTtsModel,
               ttsCloud ? (settings_.aiTtsModel.empty()
                               ? std::wstring(i18n::Text(i18n::Str::AiNotSelected))
                               : Utf8ToWide(settings_.aiTtsModel))
                        : std::wstring(L"Windows SAPI"),
               Hit::AiTtsModel, ttsCloud);
    {
        const ai::Readiness readiness = ai::CheckTextToSpeech(settings_, ttsLocalReady_);
        std::wstring note;
        Gdiplus::Color color = ui::colors::TextSecondary();
        if (readiness != ai::Readiness::Ready) {
            note = ReadinessMessage(ai::ModelRole::TextToSpeech, readiness);
            color = ui::colors::DangerText();
        } else if (ttsCloud) {
            note = i18n::Text(i18n::Str::AiTtsCloudReady);
            color = ui::colors::Success();
        } else {
            note = i18n::Text(i18n::Str::AiTtsLocalReady);
        }
        drawNote(layout_.aiTtsNote, note, color);
    }

    ui::DrawButton(graphics, fonts_, layout_.aiTtsPreview,
                   i18n::Text(i18n::Str::AiTtsPreview), ui::ButtonStyle::Secondary,
                   hover_ == Hit::AiTtsPreview, pressed_ == Hit::AiTtsPreview,
                   ttsPreview_ == nullptr);
    std::wstring ttsStatus;
    Gdiplus::Color ttsColor = ui::colors::TextSecondary();
    if (aiTtsStatus_ == AiTtsStatus::Playing) {
        ttsStatus = i18n::Text(i18n::Str::AiTtsPreviewing);
    } else if (aiTtsStatus_ == AiTtsStatus::Ok) {
        ttsStatus = i18n::Text(i18n::Str::AiTtsPreviewOk);
        ttsColor = ui::colors::Success();
    } else if (aiTtsStatus_ == AiTtsStatus::Failed) {
        ttsStatus = i18n::Format(i18n::Str::AiTtsPreviewFailed, {aiTtsDetail_});
        ttsColor = ui::colors::DangerText();
    }
    if (!ttsStatus.empty()) {
        ui::DrawText(graphics, fonts_, ttsStatus, layout_.aiTtsStatus, ui::FontRole::Small,
                     ttsColor, ui::Align::Near, ui::VAlign::Center, true);
    }
}

void SettingsWindow::DrawAbout(Gdiplus::Graphics& graphics) {
    const auto S = [&](float value) { return ui::ScaleF(value, dpi_); };
    ui::DrawLogo(graphics, layout_.aboutLogo, S(10));
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AppName), layout_.aboutTitle,
                 ui::FontRole::Big, ui::colors::Text(), ui::Align::Near,
                 ui::VAlign::Center, false);
    ui::DrawText(graphics, fonts_,
                 std::wstring(i18n::Text(i18n::Str::AboutVersion)) + L" " +
                     VSR_APP_VERSION_W,
                 layout_.aboutVersion, ui::FontRole::Small, ui::colors::TextSecondary(),
                 ui::Align::Near, ui::VAlign::Center, false);
    std::wstring build = std::wstring(i18n::Text(i18n::Str::AboutBuild)) + L" ";
#ifdef VSR_BUILD_COMMIT
    build += VSR_BUILD_COMMIT;
#else
    build += L"-";
#endif
    ui::DrawText(graphics, fonts_, build, layout_.aboutBuild, ui::FontRole::Small,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, true);
    ui::DrawTextWrapped(graphics, fonts_, i18n::Text(i18n::Str::AboutMadeFor),
                        layout_.aboutDescription, ui::FontRole::Body,
                        ui::colors::TextSecondary(), ui::Align::Near);
    ui::DrawText(graphics, fonts_, i18n::Text(i18n::Str::AboutAuthor),
                 layout_.aboutAuthorLabel, ui::FontRole::BodyStrong,
                 ui::colors::TextSecondary(), ui::Align::Near, ui::VAlign::Center, false);
    ui::DrawText(graphics, fonts_, L"Allen Cheng", layout_.aboutAuthorName,
                 ui::FontRole::Body, ui::colors::Text(), ui::Align::Near,
                 ui::VAlign::Center, false);
    ui::DrawText(graphics, fonts_, kAuthorSiteUrl, layout_.aboutAuthorSite,
                 ui::FontRole::Body,
                 hover_ == Hit::AuthorSite ? ui::colors::PrimaryHover()
                                           : ui::colors::Primary(),
                 ui::Align::Near, ui::VAlign::Center, false);
    ui::DrawText(graphics, fonts_, kAuthorGithubUrl, layout_.aboutAuthorGithub,
                 ui::FontRole::Body,
                 hover_ == Hit::AuthorGithub ? ui::colors::PrimaryHover()
                                             : ui::colors::Primary(),
                 ui::Align::Near, ui::VAlign::Center, false);
    ui::DrawButton(graphics, fonts_, layout_.aboutDiagnostics,
                   i18n::Text(i18n::Str::AboutDiagnostics), ui::ButtonStyle::Secondary,
                   hover_ == Hit::Diagnostics, pressed_ == Hit::Diagnostics, true,
                   ui::Icon::Diagnostics);
    ui::DrawButton(graphics, fonts_, layout_.aboutLogs,
                   i18n::Text(i18n::Str::AboutLogs), ui::ButtonStyle::Secondary,
                   hover_ == Hit::Logs, pressed_ == Hit::Logs, true,
                   ui::Icon::Folder);
    ui::DrawTextWrapped(graphics, fonts_, i18n::Text(i18n::Str::AboutLicense),
                        layout_.aboutLicense, ui::FontRole::Small,
                        ui::colors::TextTertiary(), ui::Align::Near);
}

} // namespace vsr::app
