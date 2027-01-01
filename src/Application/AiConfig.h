// MeetRec - AI provider presets, endpoint helpers, and model-role validation.
//
// The AI features (meeting summary, caption translation, cloud speech-to-text,
// cloud text-to-speech) all speak the OpenAI-compatible HTTP API. This file
// owns the pure logic: which providers/endpoints are preset, how URLs are
// built, whether a model name looks suitable for a role, and whether the
// configured local/cloud backend is ready to run. No network or UI here so the
// rules are unit-tested directly.
#pragma once

#include <cstddef>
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

// Alibaba DashScope (百炼) compatible-mode has no OpenAI /audio/* endpoints:
// qwen3-tts-flash and qwen-audio-asr-flash live on the native
// /api/v1/services/aigc/multimodal-generation/generation API instead.
bool IsDashScopeEndpoint(const std::string& endpoint);
std::string DashScopeNativeUrl(const std::string& endpoint);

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

// Chat model options shared by meeting summary and caption translation.
//
// Context window presets offered in Settings > AI (tokens). The value sizes
// long-transcript summarization: a transcript that fits the budget is sent in
// one request, otherwise it is split into map-reduce chunks.
constexpr int kDefaultContextWindowTokens = 128000;
const std::vector<int>& ContextWindowChoices();
int NormalizeContextWindow(int tokens);
// 1000000 -> "1M", 128000 -> "128K", 32768 -> "32768".
std::string ContextWindowLabel(int tokens);

// Conservative UTF-8 prompt size estimate: one token per non-ASCII character
// and one token per four ASCII characters. Used to keep requests inside the
// configured context window without shipping a tokenizer.
std::size_t EstimateTokensUtf8(const std::string& utf8);
std::size_t SummaryInputBudgetTokens(int contextWindowTokens, int maxOutputTokens);
// Splits a transcript into chunks that each fit within maxTokens (estimated),
// preferring line boundaries and never splitting a UTF-8 sequence.
std::vector<std::string> SplitTranscriptByTokens(const std::string& transcript,
                                                 std::size_t maxTokens);

// OpenAI-compatible /chat/completions request body. `disableThinking` adds
// DashScope's "enable_thinking": false; callers only set it for endpoints that
// document the flag (sending unknown fields to strict providers returns 400).
std::string BuildChatRequestJson(const std::string& model,
                                 const std::string& systemPrompt,
                                 const std::string& userPrompt,
                                 double temperature, int maxTokens,
                                 bool disableThinking);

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
