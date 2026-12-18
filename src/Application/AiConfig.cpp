#include "AiConfig.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>

#include <Infrastructure/Strings.h>

namespace vsr::ai {

namespace {

std::string Trim(const std::string& value) {
    std::size_t begin = 0;
    std::size_t end = value.size();
    while (begin < end &&
           std::isspace(static_cast<unsigned char>(value[begin])) != 0) {
        ++begin;
    }
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
        --end;
    }
    return value.substr(begin, end - begin);
}

bool StartsWith(const std::string& value, const char* prefix) {
    const std::string p(prefix);
    return value.size() >= p.size() && value.compare(0, p.size(), p) == 0;
}

bool ContainsAny(const std::string& lower,
                 std::initializer_list<const char*> needles) {
    for (const char* needle : needles) {
        if (lower.find(needle) != std::string::npos) return true;
    }
    return false;
}

bool IsLocalHost(const std::string& lower) {
    return StartsWith(lower, "localhost") || StartsWith(lower, "127.0.0.1") ||
           StartsWith(lower, "[::1]") || StartsWith(lower, "0.0.0.0");
}

bool IsHttpEndpoint(const std::string& endpoint) {
    return StartsWith(endpoint, "http://") || StartsWith(endpoint, "https://");
}

const char* const kNonSpeechMarkers[] = {
    "embed", "rerank", "moderation", "image", "dall-e", "stable-diffusion",
    "sdxl", "flux", "realtime"};

bool HasNonSpeechMarker(const std::string& lower) {
    for (const char* marker : kNonSpeechMarkers) {
        if (lower.find(marker) != std::string::npos) return true;
    }
    return false;
}

} // namespace

std::string ToLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

const std::vector<ProviderPreset>& ProviderPresets() {
    static const std::vector<ProviderPreset> kPresets = {
        {"openai", "OpenAI", "https://api.openai.com/v1", true},
        {"deepseek", "DeepSeek", "https://api.deepseek.com/v1", true},
        {"dashscope", "通义千问 / DashScope",
         "https://dashscope.aliyuncs.com/compatible-mode/v1", true},
        {"zhipu", "智谱 AI / BigModel", "https://open.bigmodel.cn/api/paas/v4", true},
        {"moonshot", "月之暗面 / Kimi", "https://api.moonshot.cn/v1", true},
        {"siliconflow", "硅基流动 / SiliconFlow", "https://api.siliconflow.cn/v1", true},
        {"volcengine", "火山方舟 / 豆包", "https://ark.cn-beijing.volces.com/api/v3", true},
        {"openrouter", "OpenRouter", "https://openrouter.ai/api/v1", true},
        {"groq", "Groq", "https://api.groq.com/openai/v1", true},
        {"gemini", "Google Gemini",
         "https://generativelanguage.googleapis.com/v1beta/openai", true},
        {"ollama", "Ollama（本地）", "http://localhost:11434/v1", false},
        {"custom", "自定义（OpenAI 兼容）", "", false},
    };
    return kPresets;
}

const ProviderPreset* FindProvider(const std::string& id) {
    for (const ProviderPreset& preset : ProviderPresets()) {
        if (id == preset.id) return &preset;
    }
    return nullptr;
}

bool ProviderRequiresKey(const std::string& id) {
    const ProviderPreset* preset = FindProvider(id);
    return preset != nullptr && preset->requiresKey;
}

std::string NormalizeEndpoint(const std::string& endpoint) {
    std::string value = Trim(endpoint);
    if (value.empty()) return {};
    while (!value.empty() && value.back() == '/') value.pop_back();
    if (value.empty()) return {};
    const std::string lower = ToLowerAscii(value);
    if (!IsHttpEndpoint(lower)) {
        if (IsLocalHost(lower)) return "http://" + value;
        return "https://" + value;
    }
    return value;
}

std::string ModelsUrl(const std::string& endpoint) {
    const std::string base = NormalizeEndpoint(endpoint);
    if (base.empty()) return {};
    return base + "/models";
}

std::string ChatCompletionsUrl(const std::string& endpoint) {
    const std::string base = NormalizeEndpoint(endpoint);
    if (base.empty()) return {};
    return base + "/chat/completions";
}

std::string TranscriptionsUrl(const std::string& endpoint) {
    const std::string base = NormalizeEndpoint(endpoint);
    if (base.empty()) return {};
    return base + "/audio/transcriptions";
}

std::string SpeechUrl(const std::string& endpoint) {
    const std::string base = NormalizeEndpoint(endpoint);
    if (base.empty()) return {};
    return base + "/audio/speech";
}

bool LooksLikeTranscriptionModel(const std::string& model) {
    const std::string lower = ToLowerAscii(Trim(model));
    if (lower.empty()) return false;
    if (HasNonSpeechMarker(lower)) return false;
    if (ContainsAny(lower, {"tts", "text-to-speech", "texttospeech", "cosyvoice",
                            "cosy-voice", "speech-synthesis", "speech synthesis"})) {
        return false;
    }
    return ContainsAny(lower, {"whisper", "transcribe", "transcription", "asr",
                               "sensevoice", "paraformer", "funasr", "speech-to-text",
                               "speechtotext", "-stt", "stt-", "_stt", "stt_"}) ||
           lower == "stt";
}

bool LooksLikeTtsModel(const std::string& model) {
    const std::string lower = ToLowerAscii(Trim(model));
    if (lower.empty()) return false;
    if (HasNonSpeechMarker(lower)) return false;
    if (ContainsAny(lower, {"whisper", "transcribe", "transcription", "asr",
                            "sensevoice", "paraformer", "speech-to-text",
                            "speechtotext", "-stt", "stt-", "_stt", "stt_"}) ||
        lower == "stt") {
        return false;
    }
    return ContainsAny(lower, {"tts", "text-to-speech", "texttospeech", "cosyvoice",
                               "cosy-voice", "speech-synthesis", "speech synthesis",
                               "chattts", "kokoro", "sambert", "vits", "melotts",
                               "piper", "sovits", "fish-speech", "f5-tts", "mega-tts",
                               "qwen-tts", "qwen3-tts", "index-tts", "playai-tts",
                               "orpheus", "bark", "eleven", "speech-0", "audio-speech"});
}

bool LooksLikeChatModel(const std::string& model) {
    const std::string lower = ToLowerAscii(Trim(model));
    if (lower.empty()) return false;
    if (HasNonSpeechMarker(lower)) return false;
    if (ContainsAny(lower, {"embed", "rerank", "whisper", "transcribe", "transcription",
                            "asr", "sensevoice", "paraformer", "tts",
                            "text-to-speech", "texttospeech", "cosyvoice"})) {
        return false;
    }
    return true;
}

ModelValidation ValidateModel(ModelRole role, const std::string& model) {
    if (Trim(model).empty()) return {false, "empty"};
    switch (role) {
        case ModelRole::Summary:
        case ModelRole::Translation:
            return LooksLikeChatModel(model) ? ModelValidation{true, "ok"}
                                             : ModelValidation{false, "not-chat"};
        case ModelRole::SpeechToText:
            return LooksLikeTranscriptionModel(model)
                       ? ModelValidation{true, "ok"}
                       : ModelValidation{false, "not-transcription"};
        case ModelRole::TextToSpeech:
            return LooksLikeTtsModel(model) ? ModelValidation{true, "ok"}
                                            : ModelValidation{false, "not-tts"};
    }
    return {false, "empty"};
}

std::vector<std::string> FilterModelsForRole(ModelRole role,
                                             const std::vector<std::string>& models) {
    std::vector<std::string> filtered;
    for (const std::string& model : models) {
        if (ValidateModel(role, model).valid) filtered.push_back(model);
    }
    if (filtered.empty() &&
        (role == ModelRole::Summary || role == ModelRole::Translation)) {
        return models;
    }
    return filtered;
}

bool CloudEndpointReady(const std::string& providerId, const std::string& endpoint,
                        const std::string& apiKey) {
    const std::string normalized = NormalizeEndpoint(endpoint);
    if (normalized.empty() || !IsHttpEndpoint(ToLowerAscii(normalized))) return false;
    if (ProviderRequiresKey(providerId) && Trim(apiKey).empty()) return false;
    return true;
}

bool EndpointReady(const Settings& settings) {
    return CloudEndpointReady(settings.aiProvider, settings.aiEndpoint,
                              settings.aiApiKey);
}

bool IsCloudSpeechToText(const Settings& settings) {
    return settings.aiSpeechToTextSource == "cloud";
}

bool IsCloudTts(const Settings& settings) {
    return settings.aiTtsSource == "cloud";
}

EndpointConfig EndpointConfigFromSettings(const Settings& settings) {
    EndpointConfig config;
    config.endpoint = NormalizeEndpoint(settings.aiEndpoint);
    config.apiKey = Trim(settings.aiApiKey);
    return config;
}

Readiness CheckChatModel(const Settings& settings, ModelRole role,
                         const std::string& model) {
    (void)role;
    if (Trim(model).empty()) return Readiness::Disabled;
    if (!ValidateModel(role, model).valid) return Readiness::CloudModelInvalid;
    const std::string normalized = NormalizeEndpoint(settings.aiEndpoint);
    if (normalized.empty() || !IsHttpEndpoint(ToLowerAscii(normalized))) {
        return Readiness::CloudEndpointMissing;
    }
    if (ProviderRequiresKey(settings.aiProvider) && Trim(settings.aiApiKey).empty()) {
        return Readiness::CloudKeyMissing;
    }
    return Readiness::Ready;
}

Readiness CheckSpeechToText(const Settings& settings, bool localModelReady) {
    if (!IsCloudSpeechToText(settings)) {
        return localModelReady ? Readiness::Ready : Readiness::LocalModelMissing;
    }
    const std::string model = Trim(settings.aiSpeechToTextModel);
    if (model.empty()) return Readiness::CloudModelMissing;
    if (!ValidateModel(ModelRole::SpeechToText, model).valid) {
        return Readiness::CloudModelInvalid;
    }
    const std::string normalized = NormalizeEndpoint(settings.aiEndpoint);
    if (normalized.empty() || !IsHttpEndpoint(ToLowerAscii(normalized))) {
        return Readiness::CloudEndpointMissing;
    }
    if (ProviderRequiresKey(settings.aiProvider) && Trim(settings.aiApiKey).empty()) {
        return Readiness::CloudKeyMissing;
    }
    return Readiness::Ready;
}

Readiness CheckTextToSpeech(const Settings& settings, bool localTtsReady) {
    if (!IsCloudTts(settings)) {
        return localTtsReady ? Readiness::Ready : Readiness::LocalEngineMissing;
    }
    const std::string model = Trim(settings.aiTtsModel);
    if (model.empty()) return Readiness::CloudModelMissing;
    if (!ValidateModel(ModelRole::TextToSpeech, model).valid) {
        return Readiness::CloudModelInvalid;
    }
    const std::string normalized = NormalizeEndpoint(settings.aiEndpoint);
    if (normalized.empty() || !IsHttpEndpoint(ToLowerAscii(normalized))) {
        return Readiness::CloudEndpointMissing;
    }
    if (ProviderRequiresKey(settings.aiProvider) && Trim(settings.aiApiKey).empty()) {
        return Readiness::CloudKeyMissing;
    }
    return Readiness::Ready;
}

const char* LanguageNameForCode(const std::string& code) {
    if (code == "zh-Hans" || code == "zh") return "Simplified Chinese";
    if (code == "en") return "English";
    if (code == "ja") return "Japanese";
    if (code == "ko") return "Korean";
    if (code == "fr") return "French";
    if (code == "de") return "German";
    if (code == "es") return "Spanish";
    if (code == "ru") return "Russian";
    return "English";
}

void BuildTranslationPrompts(const std::wstring& text, const std::string& targetCode,
                             std::string& systemPrompt, std::string& userPrompt) {
    const std::string language = LanguageNameForCode(targetCode);
    systemPrompt =
        "You are a translation engine for live meeting captions. Translate the user's "
        "text into " +
        language +
        ". Preserve names, numbers, and technical terms. Output only the translation, "
        "without quotes, notes, or explanations.";
    userPrompt = WideToUtf8(text);
}

namespace {

std::string SummaryLanguageName(const std::string& language) {
    if (language == "en") return "English";
    return "Simplified Chinese";
}

std::string SummaryFormatInstruction(const std::string& language) {
    return "Write the result in " + SummaryLanguageName(language) +
           ". Use Markdown with these sections: Overview, Key Discussion Points, "
           "Decisions, Action Items (owner and deadline when mentioned), and Open "
           "Questions. Be concise and do not invent facts that are not in the "
           "transcript.";
}

} // namespace

void BuildSummaryPartPrompts(const std::string& transcriptUtf8,
                             const std::string& language, int partIndex, int partCount,
                             std::string& systemPrompt, std::string& userPrompt) {
    systemPrompt =
        "You are an assistant that condenses meeting transcript excerpts. Summarize "
        "the excerpt into concise bullet points, preserving names, numbers, "
        "decisions, action items, and open questions. " +
        SummaryLanguageName(language) + " output, no extra commentary.";
    userPrompt = "Transcript part " + std::to_string(partIndex) + " of " +
                 std::to_string(partCount) + ":\n" + transcriptUtf8;
}

void BuildSummaryFinalPrompts(const std::string& notesUtf8, const std::string& language,
                              std::string& systemPrompt, std::string& userPrompt) {
    systemPrompt = "You are a meeting assistant. Produce the final meeting summary from "
                   "the transcript or notes provided. " +
                   SummaryFormatInstruction(language);
    userPrompt = notesUtf8;
}

} // namespace vsr::ai
