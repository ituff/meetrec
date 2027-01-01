#include "Settings.h"

#include <windows.h>
#include <wincrypt.h>

#include "Paths.h"
#include "Strings.h"

#include <cstdint>
#include <fstream>
#include <streambuf>
#include <vector>

#pragma comment(lib, "crypt32.lib")

namespace vsr {

namespace {

std::string Base64Encode(const std::vector<std::uint8_t>& data) {
    static const char kTable[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    std::size_t i = 0;
    while (i + 2 < data.size()) {
        const std::uint32_t triple = (static_cast<std::uint32_t>(data[i]) << 16) |
                                     (static_cast<std::uint32_t>(data[i + 1]) << 8) |
                                     static_cast<std::uint32_t>(data[i + 2]);
        out.push_back(kTable[(triple >> 18) & 0x3F]);
        out.push_back(kTable[(triple >> 12) & 0x3F]);
        out.push_back(kTable[(triple >> 6) & 0x3F]);
        out.push_back(kTable[triple & 0x3F]);
        i += 3;
    }
    if (i < data.size()) {
        const std::uint32_t remaining = static_cast<std::uint32_t>(data.size() - i);
        const std::uint32_t triple = (static_cast<std::uint32_t>(data[i]) << 16) |
                                     (i + 1 < data.size()
                                          ? static_cast<std::uint32_t>(data[i + 1]) << 8
                                          : 0u);
        out.push_back(kTable[(triple >> 18) & 0x3F]);
        out.push_back(kTable[(triple >> 12) & 0x3F]);
        out.push_back(remaining == 2 ? kTable[(triple >> 6) & 0x3F] : '=');
        out.push_back('=');
    }
    return out;
}

int Base64Value(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

std::vector<std::uint8_t> Base64Decode(const std::string& text) {
    std::vector<std::uint8_t> out;
    std::uint32_t buffer = 0;
    int bits = 0;
    for (char c : text) {
        if (c == '=' || c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
        const int value = Base64Value(c);
        if (value < 0) return {};
        buffer = (buffer << 6) | static_cast<std::uint32_t>(value);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<std::uint8_t>((buffer >> bits) & 0xFF));
        }
    }
    return out;
}

// The API key is encrypted with the current user's DPAPI key so settings.json
// and diagnostics archives never contain a usable credential in plain text.
std::string ProtectAiKey(const std::string& plain) {
    if (plain.empty()) return {};
    DATA_BLOB input = {};
    input.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(plain.data()));
    input.cbData = static_cast<DWORD>(plain.size());
    DATA_BLOB output = {};
    if (!CryptProtectData(&input, L"MeetRec AI API key", nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        return plain;
    }
    const std::vector<std::uint8_t> bytes(output.pbData,
                                          output.pbData + output.cbData);
    LocalFree(output.pbData);
    return "dpapi:" + Base64Encode(bytes);
}

std::string UnprotectAiKey(const std::string& stored) {
    if (stored.empty()) return {};
    if (stored.rfind("dpapi:", 0) != 0) return stored; // legacy plain value
    const std::vector<std::uint8_t> bytes = Base64Decode(stored.substr(6));
    if (bytes.empty()) return {};
    DATA_BLOB input = {};
    input.pbData = const_cast<BYTE*>(bytes.data());
    input.cbData = static_cast<DWORD>(bytes.size());
    DATA_BLOB output = {};
    if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        return {};
    }
    std::string plain(reinterpret_cast<const char*>(output.pbData), output.cbData);
    LocalFree(output.pbData);
    return plain;
}

} // namespace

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
        const json::Value& v = root.Find("aiProvider");
        if (v.GetType() == json::Type::String && !v.AsString().empty()) {
            settings.aiProvider = v.AsString();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("aiEndpoint");
        if (v.GetType() == json::Type::String) {
            settings.aiEndpoint = v.AsString();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("aiApiKey");
        if (v.GetType() == json::Type::String) {
            settings.aiApiKey = UnprotectAiKey(v.AsString());
            if (!v.AsString().empty() && settings.aiApiKey.empty()) anyFallback = true;
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("aiSummaryModel");
        if (v.GetType() == json::Type::String) {
            settings.aiSummaryModel = v.AsString();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("aiTranslationModel");
        if (v.GetType() == json::Type::String) {
            settings.aiTranslationModel = v.AsString();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("aiSpeechToTextSource");
        if (v.GetType() == json::Type::String) {
            const std::string value = v.AsString();
            if (value == "local" || value == "cloud") {
                settings.aiSpeechToTextSource = value;
            } else {
                anyFallback = true;
            }
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("aiSpeechToTextModel");
        if (v.GetType() == json::Type::String) {
            settings.aiSpeechToTextModel = v.AsString();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("aiTtsSource");
        if (v.GetType() == json::Type::String) {
            const std::string value = v.AsString();
            if (value == "local" || value == "cloud") {
                settings.aiTtsSource = value;
            } else {
                anyFallback = true;
            }
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("aiTtsModel");
        if (v.GetType() == json::Type::String) {
            settings.aiTtsModel = v.AsString();
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("aiContextWindow");
        if (v.GetType() == json::Type::Number) {
            const int tokens = static_cast<int>(v.AsInt(128000));
            if (tokens >= 4096 && tokens <= 8000000) {
                settings.aiContextWindow = tokens;
            } else {
                anyFallback = true;
            }
        } else if (!v.IsNull()) {
            anyFallback = true;
        }
    }
    {
        const json::Value& v = root.Find("aiAllowThinking");
        if (v.GetType() == json::Type::Boolean) {
            settings.aiAllowThinking = v.AsBool();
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
                           kv.first == "aiProvider" ||
                           kv.first == "aiEndpoint" ||
                           kv.first == "aiApiKey" ||
                           kv.first == "aiSummaryModel" ||
                           kv.first == "aiTranslationModel" ||
                           kv.first == "aiSpeechToTextSource" ||
                           kv.first == "aiSpeechToTextModel" ||
                           kv.first == "aiTtsSource" ||
                           kv.first == "aiTtsModel" ||
                           kv.first == "aiContextWindow" ||
                           kv.first == "aiAllowThinking" ||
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
    root.Set("aiProvider", json::Value(settings.aiProvider));
    root.Set("aiEndpoint", json::Value(settings.aiEndpoint));
    root.Set("aiApiKey", json::Value(ProtectAiKey(settings.aiApiKey)));
    root.Set("aiSummaryModel", json::Value(settings.aiSummaryModel));
    root.Set("aiTranslationModel", json::Value(settings.aiTranslationModel));
    root.Set("aiSpeechToTextSource", json::Value(settings.aiSpeechToTextSource));
    root.Set("aiSpeechToTextModel", json::Value(settings.aiSpeechToTextModel));
    root.Set("aiTtsSource", json::Value(settings.aiTtsSource));
    root.Set("aiTtsModel", json::Value(settings.aiTtsModel));
    root.Set("aiContextWindow", json::Value(settings.aiContextWindow));
    root.Set("aiAllowThinking", json::Value(settings.aiAllowThinking));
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
