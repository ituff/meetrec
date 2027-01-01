// Virtual Screen Recorder - user settings store (FR-090..FR-092, design.md §4.10).
#pragma once

#include <filesystem>
#include <string>

#include "Json.h"

namespace vsr {

// Quality preset names as stored in settings (spec.md §7.3).
enum class QualityPresetName { Low, Standard, High };

QualityPresetName PresetNameFromString(const std::string& s) noexcept;
const char* ToString(QualityPresetName preset) noexcept;

struct Settings {
    int schemaVersion = 1;
    std::wstring outputDirectory;      // empty = default Videos folder
    QualityPresetName preset = QualityPresetName::Standard;
    // Encoder class preference: "auto" / "hardware" / "software". Default is
    // SOFTWARE: the OS-shipped encoder avoids vendor MFT reliability issues
    // (observed AMD MFT stalls + driver degradation under repeated sessions).
    // (validated on
    // load; anything else falls back to "auto"). Interpreted by the Encoder lib.
    std::string encoderPreference = "software";
    // Recording backend: "auto" (ffmpeg when available, else Media
    // Foundation) / "ffmpeg" / "mf". The ffmpeg backend bypasses the OS
    // media stack whose encoder MFTs are unreliable on Insider builds.
    std::string encoderBackend = "auto";
    // Compress window: opt into the detected GPU encoder (QSV/NVENC/AMF).
    // x264 stays the default because it produces smaller files.
    bool compressHardwareAcceleration = false;
    bool showPreview = true;
    bool captureCursor = false;
    bool minimizeToTray = true;
    bool restoreTargetWindow = true;
    // System audio (WASAPI loopback) mixed into the recording. Opt-in: the
    // AAC encoder finalize hangs on some Insider builds (26200 observed).
    bool recordSystemAudio = false;
    // The user's microphone mixed into the same audio track as the system
    // loopback (meeting recording needs both ends of the call). On by
    // default whenever audio recording is enabled.
    bool recordMicrophone = true;
    // Audio endpoint IDs to record (empty = the Windows default). Meeting
    // apps keep their own device selection, which can differ from the
    // Windows default - recording the wrong endpoint is silent for that
    // source, so the UI lets the user match the app's devices.
    std::wstring audioOutputDeviceId;
    std::wstring audioInputDeviceId;
    // P1 meeting transcript: recognize the recording's two audio sources with
    // the local SenseVoice int8 pack and write <recording>.srt/.txt. Off by
    // default because it needs the separately distributed model pack.
    bool generateTranscript = false;
    // Post-recording subtitles: after the MP4 is finalized, decode its mixed
    // audio track and recognize it in a background job. This trades speaker
    // labels for zero CPU cost while the meeting is recorded. Ignored when
    // generateTranscript is on: the live session already writes the same
    // files, and keeping both enabled must not run the job twice.
    // On by default: a recording without subtitles is the exception, not the
    // rule, and the job runs after the meeting so it costs nothing live.
    bool generateTranscriptAfterRecording = true;
    // Show the live caption overlay while a transcript-enabled recording is
    // active. Requires generateTranscript.
    bool showLiveCaptions = true;
    // Caption overlay appearance. Keys are validated by CaptionStyle.h:
    // font: yahei|segoe|simsun|arial; size: 14..48 logical px;
    // color: auto|white|yellow|blue|green|orange;
    // position: bottom-center|top-center|bottom-left|bottom-right.
    std::string captionFont = "yahei";
    int captionFontSize = 22;
    std::string captionColor = "auto";
    std::string captionPosition = "bottom-center";
    // Free-position offset from the selected anchor, in logical pixels. The
    // user drags the overlay's top-right grip; the offset persists per anchor
    // and is reset when the anchor changes.
    int captionOffsetX = 0;
    int captionOffsetY = 0;
    // Optional online translation of live captions (Bing/Edge web endpoint;
    // only the recognized text leaves the machine, never audio).
    bool translateCaptions = false;
    std::string captionTranslationLanguage = "en";
    // Optional model-pack directory override (empty = <exe>/models/sensevoice).
    std::wstring speechModelDirectory;
    // AI configuration (Settings > AI). Every AI feature uses an
    // OpenAI-compatible endpoint. The API key is DPAPI-protected when saved to
    // settings.json and is never written to logs or diagnostics.
    std::string aiProvider = "openai";
    std::string aiEndpoint = "https://api.openai.com/v1";
    std::string aiApiKey;
    std::string aiSummaryModel;      // empty = no meeting summary
    std::string aiTranslationModel;  // empty = keep the free Bing translator
    std::string aiSpeechToTextSource = "local"; // "local" | "cloud"
    std::string aiSpeechToTextModel;
    std::string aiTtsSource = "local";          // "local" | "cloud"
    std::string aiTtsModel;
    // Chat models (meeting summary / caption translation): context window in
    // tokens sizes long-transcript summarization, and thinking controls
    // whether reasoning models may spend output tokens on hidden reasoning.
    // Off by default: reasoning can exhaust a small output budget and leave
    // the visible answer empty.
    int aiContextWindow = 128000;
    bool aiAllowThinking = false;
    // UI language: "system" follows the Windows display language; "zh-CN" and
    // "en-US" are explicit overrides. Unknown values fall back to "system".
    std::string uiLanguage = "system";
    // UI theme: "system" follows the Windows app light/dark preference;
    // "light" and "dark" pin it. Unknown values fall back to "system".
    std::string uiTheme = "system";
    // Post-recording behavior (Settings > General).
    bool showCompletionNotification = true;
    bool autoOpenOutputFolder = true;
    // Preview column share of the main window's content width (0.20..0.80).
    // The splitter between settings and preview writes this value; the left
    // column keeps a fixed minimum so every control stays usable.
    double previewPaneRatio = 0.40;
    // T103: local crash dumps are strictly opt-in and never uploaded.
    bool enableCrashDumps = false;
    // Automatic GitHub release checks (at most once per day). The timestamp is
    // Unix seconds; the notified version prevents repeat toasts.
    bool autoCheckUpdates = true;
    long long lastUpdateCheckUnix = 0;
    std::string lastNotifiedUpdateVersion;
};

class SettingsStore {
public:
    SettingsStore();

    // Loads settings; unknown fields are returned via UnknownFields() so a
    // later Save preserves them (FR-091). Missing or invalid fields fall back
    // to defaults; `usedDefaults` reports whether any fallback happened so the
    // caller can log a warning (FR-092).
    Settings Load(bool* usedDefaults = nullptr);

    // Atomically persists settings (write temp, flush, replace).
    bool Save(const Settings& settings);

    const json::Value& UnknownFields() const noexcept { return unknown_; }

private:
    std::filesystem::path path_;
    json::Value unknown_;
};

// The post-recording subtitle job runs only when the live transcript is off:
// with both options enabled the live session already writes <recording>.srt
// and <recording>.txt, so the post job would duplicate work and files.
inline bool ShouldRunPostRecordingTranscript(const Settings& settings) noexcept {
    return settings.generateTranscriptAfterRecording && !settings.generateTranscript;
}

} // namespace vsr
