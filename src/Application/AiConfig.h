// MeetRec - AI provider presets, endpoint helpers, and model-role validation.
//
// The AI features (meeting summary, caption translation, cloud speech-to-text,
// cloud text-to-speech) all speak the OpenAI-compatible HTTP API. This file
// owns the pure logic: which providers/endpoints are preset, how URLs are
// built, whether a model name looks suitable for a role, and whether the
// configured local/cloud backend is ready to run. No network or UI here so the
// rules are unit-tested directly.
#pragma once

#include <string>
#include <vector>

#include <Infrastructure/Settings.h>

namespace vsr::ai {

struct ProviderPreset {
    const char* id;
    const char* displayName;
    const char* endpoint;
    bool requiresKey;
};

const std::vector<ProviderPreset>& ProviderPresets();
const ProviderPreset* FindProvider(const std::string& id);
bool ProviderRequiresKey(const std::string& id);

enum class ModelRole { Summary, Translation, SpeechToText, TextToSpeech };

// Trims whitespace, drops trailing slashes, and adds https:// (or http:// for
// localhost) when the user typed a bare host. Returns empty for empty input.
std::string NormalizeEndpoint(const std::string& endpoint);
std::string ModelsUrl(const std::string& endpoint);
std::string ChatCompletionsUrl(const std::string& endpoint);
std::string TranscriptionsUrl(const std::string& endpoint);
std::string SpeechUrl(const std::string& endpoint);

struct ModelValidation {
    bool valid = false;
    // Stable reason code: "ok" / "empty" / "not-chat" / "not-transcription" /
    // "not-tts". The UI maps these to localized messages.
    const char* reason = "empty";
};

std::string ToLowerAscii(std::string s);

ModelValidation ValidateModel(ModelRole role, const std::string& model);
// Role-appropriate subset of a fetched model list. Chat roles fall back to the
// full list when nothing matches so a provider with unusual names stays usable.
std::vector<std::string> FilterModelsForRole(ModelRole role,
                                             const std::vector<std::string>& models);
bool LooksLikeTranscriptionModel(const std::string& model);
bool LooksLikeTtsModel(const std::string& model);
bool LooksLikeChatModel(const std::string& model);

// Whether a configured backend can actually run. Cloud* issues distinguish an
// unselected model, an incompatible model, a missing endpoint, and a missing
// API key so the settings page can point at the exact field.
enum class Readiness {
    Ready,
    Disabled,            // chat role left empty (summary off / Bing default)
    LocalModelMissing,   // local SenseVoice pack not installed
    LocalEngineMissing,  // local Windows SAPI voice unavailable
    CloudModelMissing,
    CloudModelInvalid,
    CloudEndpointMissing,
    CloudKeyMissing,
};

Readiness CheckChatModel(const Settings& settings, ModelRole role,
                         const std::string& model);
Readiness CheckSpeechToText(const Settings& settings, bool localModelReady);
Readiness CheckTextToSpeech(const Settings& settings, bool localTtsReady);
bool CloudEndpointReady(const std::string& providerId, const std::string& endpoint,
                        const std::string& apiKey);
bool EndpointReady(const Settings& settings);
bool IsCloudSpeechToText(const Settings& settings);
bool IsCloudTts(const Settings& settings);

struct EndpointConfig {
    std::string endpoint;
    std::string apiKey;
};

EndpointConfig EndpointConfigFromSettings(const Settings& settings);

// Translation target code (Edge scheme: en, zh-Hans, ja, ...) to the language
// name used in the LLM translation prompt.
const char* LanguageNameForCode(const std::string& code);

// UTF-8 prompt builders (messages are sent to ChatCompletion).
void BuildTranslationPrompts(const std::wstring& text, const std::string& targetCode,
                             std::string& systemPrompt, std::string& userPrompt);
void BuildSummaryPartPrompts(const std::string& transcriptUtf8,
                             const std::string& language, int partIndex, int partCount,
                             std::string& systemPrompt, std::string& userPrompt);
void BuildSummaryFinalPrompts(const std::string& notesUtf8,
                              const std::string& language, std::string& systemPrompt,
                              std::string& userPrompt);

} // namespace vsr::ai
