// MeetRec - settings window (General / Audio / Recording / Captions / AI / About).
#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <Application/AiConfig.h>
#include <Infrastructure/Settings.h>

#include "AudioDevices.h"
#include "UiDraw.h"

namespace vsr::app {

class ModelDownloadWindow;

class SettingsWindow {
public:
    enum class Page { General = 0, Audio = 1, Recording = 2, Captions = 3, Ai = 4, About = 5 };

    SettingsWindow(HWND owner, std::function<void()> onChanged);
    ~SettingsWindow();

    SettingsWindow(const SettingsWindow&) = delete;
    SettingsWindow& operator=(const SettingsWindow&) = delete;

    void Show(Page page);
    void ShowPage(Page page);
    // Starts the model download from outside the window (the startup reminder
    // for a missing model pack). Opens the captions page first.
    void StartModelDownload();
    bool IsOpen() const { return hwnd_ != nullptr; }
    HWND Hwnd() const noexcept { return hwnd_; }

private:
    // Which option should turn on when a model download completes. The same
    // download serves the live transcript and the post-recording job; the
    // generic download button belongs to the transcript row.
    enum class PendingModelEnable { None, Transcript, PostTranscript };

    struct ModelFetchState {
        std::mutex mutex;
        bool done = false;
        bool ok = false;
        std::string endpoint;
        std::string apiKey;
        std::vector<std::string> models;
        std::wstring error;
    };

    struct TtsPreviewState {
        std::mutex mutex;
        bool done = false;
        bool ok = false;
        std::wstring error;
    };

    enum class AiFetchStatus { Idle, Fetching, Ok, Failed, Stale };
    enum class AiTtsStatus { Idle, Playing, Ok, Failed };

    enum class Hit {
        None,
        CloseButton,
        MinimizeButton,
        NavGeneral,
        NavAudio,
        NavRecording,
        NavCaptions,
        NavAi,
        NavAbout,
        Browse,
        Notification,
        AutoOpen,
        MinimizeTray,
        AutoUpdate,
        Language,
        Theme,
        Transcript,
        PostTranscript,
        LiveCaptions,
        CaptionFont,
        CaptionSize,
        CaptionColor,
        CaptionPosition,
        DownloadModel,
        Translation,
        TranslationLanguage,
        SystemAudio,
        Mic,
        OutputDevice,
        InputDevice,
        Quality,
        Encoder,
        Cursor,
        Preview,
        Diagnostics,
        Logs,
        AuthorSite,
        AuthorGithub,
        AiProvider,
        AiFetchModels,
        AiSummaryModel,
        AiTranslationModel,
        AiSttLocal,
        AiSttCloud,
        AiSttModel,
        AiTtsLocal,
        AiTtsCloud,
        AiTtsModel,
        AiTtsPreview,
    };

    struct HitTarget {
        Hit id = Hit::None;
        Gdiplus::RectF rect;
    };

    struct Layout {
        Gdiplus::RectF titleBar;
        Gdiplus::RectF logo;
        Gdiplus::RectF title;
        Gdiplus::RectF minimize;
        Gdiplus::RectF close;
        Gdiplus::RectF nav[6];
        Gdiplus::RectF content;

        Gdiplus::RectF saveLabel;
        Gdiplus::RectF saveField;
        Gdiplus::RectF browse;
        Gdiplus::RectF fileNameLabel;
        Gdiplus::RectF fileNameField;
        Gdiplus::RectF fileNameNote;
        Gdiplus::RectF afterLabel;
        Gdiplus::RectF notificationBox;
        Gdiplus::RectF notificationLabel;
        Gdiplus::RectF autoOpenBox;
        Gdiplus::RectF autoOpenLabel;
        Gdiplus::RectF trayBox;
        Gdiplus::RectF trayLabel;
        Gdiplus::RectF trayNote;
        Gdiplus::RectF autoUpdateBox;
        Gdiplus::RectF autoUpdateLabel;
        Gdiplus::RectF autoUpdateNote;
        Gdiplus::RectF languageLabel;
        Gdiplus::RectF languageField;
        Gdiplus::RectF themeLabel;
        Gdiplus::RectF themeField;
        Gdiplus::RectF transcriptBox;
        Gdiplus::RectF transcriptLabel;
        Gdiplus::RectF transcriptNote;
        Gdiplus::RectF modelDownloadButton;
        Gdiplus::RectF postTranscriptBox;
        Gdiplus::RectF postTranscriptLabel;
        Gdiplus::RectF postTranscriptNote;
        Gdiplus::RectF liveCaptionBox;
        Gdiplus::RectF liveCaptionLabel;
        Gdiplus::RectF liveCaptionNote;
        Gdiplus::RectF captionStyleLabel;
        Gdiplus::RectF captionFontLabel;
        Gdiplus::RectF captionFontField;
        Gdiplus::RectF captionSizeLabel;
        Gdiplus::RectF captionSizeField;
        Gdiplus::RectF captionColorLabel;
        Gdiplus::RectF captionColorField;
        Gdiplus::RectF captionPositionLabel;
        Gdiplus::RectF captionPositionField;

        Gdiplus::RectF captionsHint;
        Gdiplus::RectF translationBox;
        Gdiplus::RectF translationLabel;
        Gdiplus::RectF translationLanguageLabel;
        Gdiplus::RectF translationLanguageField;
        Gdiplus::RectF translationNote;

        Gdiplus::RectF audioHint;
        Gdiplus::RectF audioCard[2];
        Gdiplus::RectF audioTitle[2];
        Gdiplus::RectF audioToggle[2];
        Gdiplus::RectF audioDevice[2];

        Gdiplus::RectF recordingHint;
        Gdiplus::RectF qualityLabel;
        Gdiplus::RectF qualityField;
        Gdiplus::RectF encoderLabel;
        Gdiplus::RectF encoderField;
        Gdiplus::RectF cursorBox;
        Gdiplus::RectF cursorLabel;
        Gdiplus::RectF previewBox;
        Gdiplus::RectF previewLabel;

        Gdiplus::RectF aiHint;
        Gdiplus::RectF aiProviderLabel;
        Gdiplus::RectF aiProviderField;
        Gdiplus::RectF aiEndpointLabel;
        Gdiplus::RectF aiEndpointField;
        Gdiplus::RectF aiApiKeyLabel;
        Gdiplus::RectF aiApiKeyField;
        Gdiplus::RectF aiFetchButton;
        Gdiplus::RectF aiStatus;
        Gdiplus::RectF aiSectionModels;
        Gdiplus::RectF aiSummaryLabel;
        Gdiplus::RectF aiSummaryField;
        Gdiplus::RectF aiSummaryNote;
        Gdiplus::RectF aiTranslationLabel;
        Gdiplus::RectF aiTranslationField;
        Gdiplus::RectF aiTranslationNote;
        Gdiplus::RectF aiSttLabel;
        Gdiplus::RectF aiSttLocal;
        Gdiplus::RectF aiSttCloud;
        Gdiplus::RectF aiSttModel;
        Gdiplus::RectF aiSttNote;
        Gdiplus::RectF aiTtsLabel;
        Gdiplus::RectF aiTtsLocal;
        Gdiplus::RectF aiTtsCloud;
        Gdiplus::RectF aiTtsModel;
        Gdiplus::RectF aiTtsNote;
        Gdiplus::RectF aiTtsPreview;
        Gdiplus::RectF aiTtsStatus;

        Gdiplus::RectF aboutLogo;
        Gdiplus::RectF aboutTitle;
        Gdiplus::RectF aboutVersion;
        Gdiplus::RectF aboutBuild;
        Gdiplus::RectF aboutDescription;
        Gdiplus::RectF aboutAuthorLabel;
        Gdiplus::RectF aboutAuthorName;
        Gdiplus::RectF aboutAuthorSite;
        Gdiplus::RectF aboutAuthorGithub;
        Gdiplus::RectF aboutDiagnostics;
        Gdiplus::RectF aboutLogs;
        Gdiplus::RectF aboutLicense;
    };

    static LRESULT CALLBACK WndProcThunk(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK EditSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                             UINT_PTR id, DWORD_PTR ref);
    LRESULT WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    void CreateWindowIfNeeded();
    void OnCreate();
    void OnDpiChanged(UINT dpi);
    void LoadSettings();
    void RefreshSpeechModelStatus();
    void SaveAndNotify();
    void ApplyLanguage();
    void RefreshAudioDevices();
    void UpdateLayout();
    void BuildHits();
    Hit HitTest(POINT point) const;
    bool IsHitEnabled(Hit id) const;
    void SetHover(Hit hit);
    void Activate(Hit id);
    void CycleFocus(bool backwards);
    void Paint(HDC targetDc = nullptr);
    void Draw(Gdiplus::Graphics& graphics, int width, int height);
    void DrawTitleBar(Gdiplus::Graphics& graphics);
    void DrawNav(Gdiplus::Graphics& graphics);
    void DrawGeneral(Gdiplus::Graphics& graphics);
    void DrawAudio(Gdiplus::Graphics& graphics);
    void DrawRecording(Gdiplus::Graphics& graphics);
    void DrawCaptions(Gdiplus::Graphics& graphics);
    void DrawAi(Gdiplus::Graphics& graphics);
    void DrawAbout(Gdiplus::Graphics& graphics);
    void DrawField(Gdiplus::Graphics& graphics, const Gdiplus::RectF& rect,
                   const std::wstring& text, bool hover, bool chevron = true);
    void DrawCheckRow(Gdiplus::Graphics& graphics, const Gdiplus::RectF& box,
                      const Gdiplus::RectF& label, const std::wstring& text, bool checked,
                      Hit id, bool enabled = true);
    void DrawToggleRow(Gdiplus::Graphics& graphics, const Gdiplus::RectF& card,
                       const Gdiplus::RectF& title, const Gdiplus::RectF& toggle,
                       const std::wstring& label, bool on, Hit id);
    void ShowLanguageMenu();
    void ShowThemeMenu();
    void ShowQualityMenu();
    void ShowEncoderMenu();
    void ShowDeviceMenu(bool output);
    void ShowCaptionFontMenu();
    void ShowCaptionSizeMenu();
    void ShowCaptionColorMenu();
    void ShowCaptionPositionMenu();
    void ShowTranslationLanguageMenu();
    void ShowAiProviderMenu();
    void ShowModelMenu(ai::ModelRole role, const Gdiplus::RectF& field);
    void ApplyModelChoice(ai::ModelRole role, const std::string& model);
    void SetAiSource(bool speechToText, const std::string& source);
    void FetchAiModels();
    void OnModelFetchComplete();
    void StartTtsPreview();
    void OnTtsPreviewComplete();
    bool EnsureAiFetchConfig();
    bool ModelListMatchesSettings() const;
    void RefreshLocalTtsStatus();
    std::wstring ReadinessMessage(ai::ModelRole role, ai::Readiness readiness) const;
    void ShowModelDownload();
    void BrowseForFolder();
    void ShowDiagnostics();
    void OpenLogs();

    static std::wstring DefaultOutputDirectory();
    std::wstring DeviceLabel(bool output) const;
    void FlushEdits();

    HWND hwnd_ = nullptr;
    HWND owner_ = nullptr;
    std::unique_ptr<ModelDownloadWindow> modelDownload_;
    HWND pathEdit_ = nullptr;
    HWND endpointEdit_ = nullptr;
    HWND apiKeyEdit_ = nullptr;
    std::function<void()> onChanged_;
    Page page_ = Page::General;
    UINT dpi_ = 96;
    ui::Fonts fonts_;
    Settings settings_;
    std::vector<audio::EndpointItem> outputDevices_;
    std::vector<audio::EndpointItem> inputDevices_;
    std::wstring defaultOutputName_;
    std::wstring defaultInputName_;
    std::vector<std::string> languageValues_;
    Layout layout_;
    bool speechModelReady_ = false;
    std::wstring speechModelDirectory_;
    bool ttsLocalReady_ = false;
    std::vector<std::string> modelList_;
    std::string modelListEndpoint_;
    std::string modelListApiKey_;
    AiFetchStatus aiFetchStatus_ = AiFetchStatus::Idle;
    std::wstring aiFetchDetail_;
    std::shared_ptr<ModelFetchState> modelFetch_;
    AiTtsStatus aiTtsStatus_ = AiTtsStatus::Idle;
    std::wstring aiTtsDetail_;
    std::shared_ptr<TtsPreviewState> ttsPreview_;
    PendingModelEnable pendingModelEnable_ = PendingModelEnable::None;
    std::vector<HitTarget> hits_;
    Hit hover_ = Hit::None;
    Hit pressed_ = Hit::None;
    Hit focus_ = Hit::None;
    bool keyboardFocus_ = false;
    bool trackingMouse_ = false;
    bool loadingEdit_ = false;
    bool browseRunning_ = false;
    HFONT editFont_ = nullptr;
    HBRUSH editBrush_ = nullptr;
    COLORREF editBrushColor_ = CLR_INVALID;
    HDC memDc_ = nullptr;
    HBITMAP memBmp_ = nullptr;
    int memWidth_ = 0;
    int memHeight_ = 0;
};

} // namespace vsr::app
