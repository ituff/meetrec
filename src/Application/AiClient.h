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
ChatResult ChatCompletion(const EndpointConfig& config, const std::string& model,
                          const std::string& systemPrompt, const std::string& userPrompt,
                          double temperature = 0.2, int maxTokens = 0,
                          int timeoutMs = 120000);
TranscriptionResult TranscribeAudio(const EndpointConfig& config,
                                    const std::string& model,
                                    const std::vector<char>& wav,
                                    const std::string& filename,
                                    const std::string& language);
SpeechResult SynthesizeSpeech(const EndpointConfig& config, const std::string& model,
                              const std::wstring& text,
                              const std::string& voice = "alloy");

// Pure helpers (unit-tested without network access).
std::vector<std::string> ParseModelList(const std::string& body, bool* ok = nullptr);
std::wstring ParseChatContent(const std::string& body, bool* ok = nullptr);
TranscriptionResult ParseTranscriptionResponse(const std::string& body);
std::vector<char> BuildWavFromPcm16Mono(const char* pcm, std::size_t bytes,
                                        std::uint32_t sampleRate);
std::vector<std::wstring> SplitPlainTextIntoCues(const std::wstring& text, bool chinese);
std::string BuildMultipartTranscriptionBody(const std::string& boundary,
                                            const std::string& model,
                                            const std::string& filename,
                                            const std::string& language,
                                            const std::string& responseFormat,
                                            const std::vector<char>& wav);

} // namespace vsr::ai
