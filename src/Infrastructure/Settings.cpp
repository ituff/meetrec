#include "Settings.h"

#include <windows.h>

#include "Paths.h"
#include "Strings.h"

#include <fstream>
#include <streambuf>

namespace vsr {

QualityPresetName PresetNameFromString(const std::string& s) noexcept {
    if (s == "low") return QualityPresetName::Low;
    if (s == "high") return QualityPresetName::High;
    return QualityPresetName::Standard;
}

const char* ToString(QualityPresetName preset) noexcept {
    switch (preset) {
        case QualityPresetName::Low: return "low";
        case QualityPresetName::High: return "high";
        case QualityPresetName::Standard: return "standard";
    }
    return "standard";
}

SettingsStore::SettingsStore() : path_(SettingsPath()) {}

Settings SettingsStore::Load(bool* usedDefaults) {
    if (usedDefaults) *usedDefaults = false;
    unknown_ = json::Value{};

    std::ifstream file(path_, std::ios::binary);
    if (!file.good()) {
        if (usedDefaults) *usedDefaults = true;
        return Settings{};
    }
    std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    bool parsed = false;
    const json::Value root = json::Parse(text, &parsed);
    if (!parsed || root.GetType() != json::Type::Object) {
        if (usedDefaults) *usedDefaults = true;
        return Settings{};
    }

    Settings settings;
    bool anyFallback = false;

    // Known fields; invalid types fall back to defaults (FR-092).
    {
        const json::Value& v = root.Find("schemaVersion");
        if (v.GetType() == json::Type::Number) {
            settings.schemaVersion = static_cast<int>(v.AsInt(1));
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("outputDirectory");
        if (v.GetType() == json::Type::String) {
            settings.outputDirectory = Utf8ToWide(v.AsString());
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("qualityPreset");
        if (v.GetType() == json::Type::String) {
            settings.preset = PresetNameFromString(v.AsString());
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("encoderPreference");
        if (v.GetType() == json::Type::String) {
            const std::string value = v.AsString();
            if (value == "auto" || value == "hardware" || value == "software") {
                settings.encoderPreference = value;
            } else {
                anyFallback = true;
            }
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("encoderBackend");
        if (v.GetType() == json::Type::String) {
            const std::string value = v.AsString();
            if (value == "auto" || value == "ffmpeg" || value == "mf") {
                settings.encoderBackend = value;
            } else {
                anyFallback = true;
            }
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("recordSystemAudio");
        if (v.GetType() == json::Type::Boolean) settings.recordSystemAudio = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("recordMicrophone");
        if (v.GetType() == json::Type::Boolean) settings.recordMicrophone = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("audioOutputDeviceId");
        if (v.GetType() == json::Type::String) {
            settings.audioOutputDeviceId = Utf8ToWide(v.AsString());
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("audioInputDeviceId");
        if (v.GetType() == json::Type::String) {
            settings.audioInputDeviceId = Utf8ToWide(v.AsString());
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("generateTranscript");
        if (v.GetType() == json::Type::Boolean) settings.generateTranscript = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("generateTranscriptAfterRecording");
        if (v.GetType() == json::Type::Boolean) {
            settings.generateTranscriptAfterRecording = v.AsBool();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("showLiveCaptions");
        if (v.GetType() == json::Type::Boolean) settings.showLiveCaptions = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("captionFont");
        if (v.GetType() == json::Type::String) settings.captionFont = v.AsString();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("captionFontSize");
        if (v.GetType() == json::Type::Number) {
            const int size = static_cast<int>(v.AsInt(22));
            if (size >= 14 && size <= 48) settings.captionFontSize = size;
            else anyFallback = true;
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("captionColor");
        if (v.GetType() == json::Type::String) settings.captionColor = v.AsString();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("captionPosition");
        if (v.GetType() == json::Type::String) settings.captionPosition = v.AsString();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("captionOffsetX");
        if (v.GetType() == json::Type::Number) {
            const int offset = static_cast<int>(v.AsInt(0));
            if (offset >= -10000 && offset <= 10000) settings.captionOffsetX = offset;
            else anyFallback = true;
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("captionOffsetY");
        if (v.GetType() == json::Type::Number) {
            const int offset = static_cast<int>(v.AsInt(0));
            if (offset >= -10000 && offset <= 10000) settings.captionOffsetY = offset;
            else anyFallback = true;
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("translateCaptions");
        if (v.GetType() == json::Type::Boolean) settings.translateCaptions = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("captionTranslationLanguage");
        if (v.GetType() == json::Type::String) {
            settings.captionTranslationLanguage = v.AsString();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("speechModelDirectory");
        if (v.GetType() == json::Type::String) {
            settings.speechModelDirectory = Utf8ToWide(v.AsString());
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("showPreview");
        if (v.GetType() == json::Type::Boolean) settings.showPreview = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("compressHardwareAcceleration");
        if (v.GetType() == json::Type::Boolean) {
            settings.compressHardwareAcceleration = v.AsBool();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("captureCursor");
        if (v.GetType() == json::Type::Boolean) settings.captureCursor = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("minimizeToTray");
        if (v.GetType() == json::Type::Boolean) settings.minimizeToTray = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("restoreTargetWindow");
        if (v.GetType() == json::Type::Boolean) settings.restoreTargetWindow = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("enableCrashDumps");
        if (v.GetType() == json::Type::Boolean) settings.enableCrashDumps = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("autoCheckUpdates");
        if (v.GetType() == json::Type::Boolean) settings.autoCheckUpdates = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("lastUpdateCheckUnix");
        if (v.GetType() == json::Type::Number) {
            settings.lastUpdateCheckUnix = v.AsInt(0);
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("lastNotifiedUpdateVersion");
        if (v.GetType() == json::Type::String) {
            settings.lastNotifiedUpdateVersion = v.AsString();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("uiTheme");
        if (v.GetType() == json::Type::String) {
            const std::string value = v.AsString();
            if (value == "system" || value == "light" || value == "dark") {
                settings.uiTheme = value;
            } else {
                anyFallback = true;
            }
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("uiLanguage");
        if (v.GetType() == json::Type::String) {
            const std::string value = v.AsString();
            if (value == "system" || value == "zh-CN" || value == "en-US") {
                settings.uiLanguage = value;
            } else {
                anyFallback = true;
            }
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("showCompletionNotification");
        if (v.GetType() == json::Type::Boolean) {
            settings.showCompletionNotification = v.AsBool();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("autoOpenOutputFolder");
        if (v.GetType() == json::Type::Boolean) settings.autoOpenOutputFolder = v.AsBool();
        else if (!v.IsNull()) anyFallback = true;
    }
    {
        const json::Value& v = root.Find("previewPaneRatio");
        if (v.GetType() == json::Type::Number) {
            const double ratio = v.AsNumber(0.40);
            if (ratio >= 0.15 && ratio <= 0.85) {
                settings.previewPaneRatio = ratio;
            } else {
                anyFallback = true;
            }
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }

    // Preserve unknown fields verbatim (FR-091).
    for (const auto& kv : root.AsObject()) {
        const bool known = kv.first == "schemaVersion" || kv.first == "outputDirectory" ||
                           kv.first == "encoderPreference" ||
                           kv.first == "encoderBackend" ||
                           kv.first == "compressHardwareAcceleration" ||
                           kv.first == "qualityPreset" || kv.first == "showPreview" ||
                           kv.first == "captureCursor" || kv.first == "minimizeToTray" ||
                           kv.first == "restoreTargetWindow" ||
                           kv.first == "recordSystemAudio" ||
                           kv.first == "recordMicrophone" ||
                           kv.first == "audioOutputDeviceId" ||
                           kv.first == "audioInputDeviceId" ||
                           kv.first == "generateTranscript" ||
                           kv.first == "generateTranscriptAfterRecording" ||
                           kv.first == "showLiveCaptions" ||
                           kv.first == "captionFont" ||
                           kv.first == "captionFontSize" ||
                           kv.first == "captionColor" ||
                           kv.first == "captionPosition" ||
                           kv.first == "captionOffsetX" ||
                           kv.first == "captionOffsetY" ||
                           kv.first == "translateCaptions" ||
                           kv.first == "captionTranslationLanguage" ||
                           kv.first == "speechModelDirectory" ||
                           kv.first == "enableCrashDumps" ||
                           kv.first == "autoCheckUpdates" ||
                           kv.first == "lastUpdateCheckUnix" ||
                           kv.first == "lastNotifiedUpdateVersion" ||
                           kv.first == "uiLanguage" ||
                           kv.first == "uiTheme" ||
                           kv.first == "showCompletionNotification" ||
                           kv.first == "autoOpenOutputFolder" ||
                           kv.first == "previewPaneRatio";
        if (!known) {
            unknown_.Set(kv.first, kv.second);
        }
    }

    if (anyFallback) {
        if (usedDefaults) *usedDefaults = true;
    }
    return settings;
}

bool SettingsStore::Save(const Settings& settings) {
    json::Value root{json::Object{}};
    root.Set("schemaVersion", json::Value(settings.schemaVersion));
    root.Set("outputDirectory", json::Value(WideToUtf8(settings.outputDirectory)));
    root.Set("qualityPreset", json::Value(ToString(settings.preset)));
    root.Set("encoderPreference", json::Value(settings.encoderPreference));
    root.Set("encoderBackend", json::Value(settings.encoderBackend));
    root.Set("compressHardwareAcceleration",
             json::Value(settings.compressHardwareAcceleration));
    root.Set("showPreview", json::Value(settings.showPreview));
    root.Set("captureCursor", json::Value(settings.captureCursor));
    root.Set("minimizeToTray", json::Value(settings.minimizeToTray));
    root.Set("restoreTargetWindow", json::Value(settings.restoreTargetWindow));
    root.Set("recordSystemAudio", json::Value(settings.recordSystemAudio));
    root.Set("recordMicrophone", json::Value(settings.recordMicrophone));
    root.Set("audioOutputDeviceId", json::Value(WideToUtf8(settings.audioOutputDeviceId)));
    root.Set("audioInputDeviceId", json::Value(WideToUtf8(settings.audioInputDeviceId)));
    root.Set("generateTranscript", json::Value(settings.generateTranscript));
    root.Set("generateTranscriptAfterRecording",
             json::Value(settings.generateTranscriptAfterRecording));
    root.Set("showLiveCaptions", json::Value(settings.showLiveCaptions));
    root.Set("captionFont", json::Value(settings.captionFont));
    root.Set("captionFontSize", json::Value(settings.captionFontSize));
    root.Set("captionColor", json::Value(settings.captionColor));
    root.Set("captionPosition", json::Value(settings.captionPosition));
    root.Set("captionOffsetX", json::Value(settings.captionOffsetX));
    root.Set("captionOffsetY", json::Value(settings.captionOffsetY));
    root.Set("translateCaptions", json::Value(settings.translateCaptions));
    root.Set("captionTranslationLanguage",
             json::Value(settings.captionTranslationLanguage));
    root.Set("speechModelDirectory", json::Value(WideToUtf8(settings.speechModelDirectory)));
    root.Set("enableCrashDumps", json::Value(settings.enableCrashDumps));
    root.Set("autoCheckUpdates", json::Value(settings.autoCheckUpdates));
    root.Set("lastUpdateCheckUnix",
             json::Value(static_cast<double>(settings.lastUpdateCheckUnix)));
    root.Set("lastNotifiedUpdateVersion",
             json::Value(settings.lastNotifiedUpdateVersion));
    root.Set("uiLanguage", json::Value(settings.uiLanguage));
    root.Set("uiTheme", json::Value(settings.uiTheme));
    root.Set("showCompletionNotification", json::Value(settings.showCompletionNotification));
    root.Set("autoOpenOutputFolder", json::Value(settings.autoOpenOutputFolder));
    root.Set("previewPaneRatio", json::Value(settings.previewPaneRatio));

    // Re-attach preserved unknown keys verbatim (FR-091).
    if (unknown_.GetType() == json::Type::Object) {
        for (const auto& kv : unknown_.AsObject()) {
            root.Set(kv.first, kv.second);
        }
    }

    // Atomic replacement: write temp -> flush -> replace (design.md §4.10).
    const std::filesystem::path temp = path_.wstring() + L".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out.good()) return false;
        const std::string text = root.Serialize();
        out.write(text.c_str(), static_cast<std::streamsize>(text.size()));
        out.flush();
        if (!out.good()) {
            out.close();
            DeleteFileW(temp.c_str());
            return false;
        }
    }
    if (!MoveFileExW(temp.c_str(), path_.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(temp.c_str());
        return false;
    }
    return true;
}

} // namespace vsr
