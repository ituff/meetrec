// MeetRec - OpenAI-compatible HTTP client for the AI features.
//
// One small WinHTTP layer serves model listing, chat completions (summary and
// caption translation), audio transcription (multipart upload), and speech
// synthesis. Every call is synchronous and must run off the UI thread. The API
// key is sent only in the Authorization header and is never logged.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "AiConfig.h"

namespace vsr::ai {

struct ModelListResult {
    bool ok = false;
    unsigned long status = 0;
    std::vector<std::string> models;
    std::wstring error;
};

struct ChatResult {
    bool ok = false;
    unsigned long status = 0;
    std::wstring text;
    std::wstring error;
    // Raw finish_reason of the last response ("stop", "length", ...) and
    // whether the model returned hidden reasoning content. Used to explain
    // empty responses from thinking models and to decide on a retry.
    std::string finishReason;
    bool hadReasoning = false;
};

// Parsed /chat/completions body. `parsed` is true only when visible text was
// extracted; reasoning_content is reported but never used as the answer.
struct ChatParseResult {
    bool parsed = false;
    std::wstring text;
    std::string finishReason;
    bool hasReasoning = false;
};

struct TranscriptionSegment {
    double startSeconds = 0.0;
    double endSeconds = 0.0;
    std::wstring text;
};

struct TranscriptionResult {
    bool ok = false;
    unsigned long status = 0;
    std::wstring text;
    std::vector<TranscriptionSegment> segments;
    std::wstring error;
};

struct SpeechResult {
    bool ok = false;
    unsigned long status = 0;
    std::vector<char> audio;
    std::string contentType;
    std::wstring error;
};

ModelListResult ListModels(const EndpointConfig& config);
// `allowThinking` = false asks reasoning models to skip hidden reasoning.
// Only endpoints that document the flag receive it (DashScope's
// enable_thinking); other providers keep their default behaviour.
ChatResult ChatCompletion(const EndpointConfig& config, const std::string& model,
                          const std::string& systemPrompt, const std::string& userPrompt,
                          double temperature = 0.2, int maxTokens = 0,
                          int timeoutMs = 120000, bool allowThinking = true);
TranscriptionResult TranscribeAudio(const EndpointConfig& config,
                                    const std::string& model,
                                    const std::vector<char>& wav,
                                    const std::string& filename,
                                    const std::string& language);
SpeechResult SynthesizeSpeech(const EndpointConfig& config, const std::string& model,
                              const std::wstring& text,
                              const std::string& voice = "alloy");

// Level statistics for a 16-bit mono PCM block. Cloud ASR endpoints reject
// audio without speech (DashScope answers HTTP 400 with an empty JSON body),
// so callers use these helpers to skip silent chunks before uploading and to
// trim the silent tail of a recording.
struct Pcm16Level {
    double rms = 0.0;       // full-scale counts (0..32768)
    double loudShare = 0.0; // share of samples at/above kLoudSampleThreshold
};
inline constexpr std::int16_t kLoudSampleThreshold = 500; // ~-36 dBFS
Pcm16Level MeasurePcm16(const char* pcm, std::size_t bytes);
// Digital silence: almost no energy and almost no loud samples. A short click
// at the end of a silent tail does not make a block count as speech.
bool IsSilentPcm16(const char* pcm, std::size_t bytes);
// One-second speech window: loud enough overall, or dense enough in loud
// samples to be a voice rather than an isolated click.
bool IsSpeechWindowPcm16(const char* pcm, std::size_t bytes);

// Pure helpers (unit-tested without network access).
std::vector<std::string> ParseModelList(const std::string& body, bool* ok = nullptr);
ChatParseResult ParseChatResponse(const std::string& body);
std::wstring ParseChatContent(const std::string& body, bool* ok = nullptr);
TranscriptionResult ParseTranscriptionResponse(const std::string& body);
std::vector<char> BuildWavFromPcm16Mono(const char* pcm, std::size_t bytes,
                                        std::uint32_t sampleRate);
std::vector<std::wstring> SplitPlainTextIntoCues(const std::wstring& text, bool chinese);
std::wstring ParseDashScopeAsrText(const std::string& body, bool* ok = nullptr);
std::string BuildDashScopeTtsRequestJson(const std::string& model,
                                         const std::wstring& text);
std::string BuildDashScopeAsrRequestJson(const std::string& model,
                                         const std::vector<char>& wav);
std::string BuildMultipartTranscriptionBody(const std::string& boundary,
                                            const std::string& model,
                                            const std::string& filename,
                                            const std::string& language,
                                            const std::string& responseFormat,
                                            const std::vector<char>& wav);

} // namespace vsr::ai
