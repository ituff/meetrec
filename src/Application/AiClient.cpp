#include "AiClient.h"

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <utility>

#include <Infrastructure/Json.h>
#include <Infrastructure/Strings.h>

#pragma comment(lib, "winhttp.lib")

namespace vsr::ai {

namespace {

constexpr wchar_t kUserAgent[] = L"MeetRec/1.0";

class InternetHandle {
public:
    explicit InternetHandle(HINTERNET handle = nullptr) : handle_(handle) {}
    ~InternetHandle() { Reset(); }
    InternetHandle(const InternetHandle&) = delete;
    InternetHandle& operator=(const InternetHandle&) = delete;
    InternetHandle(InternetHandle&& other) noexcept : handle_(other.handle_) {
        other.handle_ = nullptr;
    }
    InternetHandle& operator=(InternetHandle&& other) noexcept {
        if (this != &other) {
            Reset(other.handle_);
            other.handle_ = nullptr;
        }
        return *this;
    }
    HINTERNET Get() const noexcept { return handle_; }
    void Reset(HINTERNET handle = nullptr) {
        if (handle_ != nullptr) WinHttpCloseHandle(handle_);
        handle_ = handle;
    }

private:
    HINTERNET handle_ = nullptr;
};

struct HttpReply {
    bool transportOk = false;
    unsigned long status = 0;
    std::string body;
    std::wstring error;
};

std::wstring WinHttpErrorText(const wchar_t* what) {
    const DWORD code = GetLastError();
    wchar_t buffer[64] = {};
    std::swprintf(buffer, sizeof(buffer) / sizeof(buffer[0]), L"0x%08lX",
                  static_cast<unsigned long>(code));
    return std::wstring(what) + L" failed (" + buffer + L")";
}

bool IsLocalHostName(const std::wstring& host) {
    const std::wstring lower = ToLower(host);
    return lower == L"localhost" || lower == L"127.0.0.1" || lower == L"::1" ||
           lower == L"[::1]";
}

HttpReply HttpRequest(const std::wstring& method, const std::wstring& url,
                      const std::wstring& headers, const std::string* body,
                      int timeoutMs, std::size_t maxBytes) {
    HttpReply reply;
    if (url.empty()) {
        reply.error = L"The endpoint is empty.";
        return reply;
    }

    std::wstring urlCopy = url;
    URL_COMPONENTS components = {};
    components.dwStructSize = sizeof(components);
    components.dwSchemeLength = static_cast<DWORD>(-1);
    components.dwHostNameLength = static_cast<DWORD>(-1);
    components.dwUrlPathLength = static_cast<DWORD>(-1);
    components.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(urlCopy.c_str(), static_cast<DWORD>(urlCopy.size()), 0,
                         &components)) {
        reply.error = WinHttpErrorText(L"WinHttpCrackUrl");
        return reply;
    }
    if (components.nScheme != INTERNET_SCHEME_HTTP &&
        components.nScheme != INTERNET_SCHEME_HTTPS) {
        reply.error = L"Only http:// and https:// endpoints are supported.";
        return reply;
    }
    std::wstring host(components.lpszHostName, components.dwHostNameLength);
    std::wstring path(components.lpszUrlPath, components.dwUrlPathLength);
    if (components.dwExtraInfoLength > 0) {
        path.append(components.lpszExtraInfo, components.dwExtraInfoLength);
    }
    if (path.empty()) path = L"/";
    if (path[0] != L'/') path.insert(path.begin(), L'/');
    const bool secure = components.nScheme == INTERNET_SCHEME_HTTPS;
    const bool local = IsLocalHostName(host);

    InternetHandle session;
    InternetHandle connection;
    InternetHandle request;
    session.Reset(WinHttpOpen(kUserAgent,
                              local ? WINHTTP_ACCESS_TYPE_NO_PROXY
                                    : WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (session.Get() == nullptr) {
        reply.error = WinHttpErrorText(L"WinHttpOpen");
        return reply;
    }
    const int timeout = timeoutMs > 0 ? timeoutMs : 30000;
    WinHttpSetTimeouts(session.Get(), timeout, timeout, timeout, timeout);

    connection.Reset(WinHttpConnect(session.Get(), host.c_str(), components.nPort, 0));
    if (connection.Get() == nullptr) {
        reply.error = WinHttpErrorText(L"WinHttpConnect");
        return reply;
    }
    DWORD flags = secure ? WINHTTP_FLAG_SECURE : 0;
    request.Reset(WinHttpOpenRequest(connection.Get(), method.c_str(), path.c_str(),
                                     nullptr, WINHTTP_NO_REFERER,
                                     WINHTTP_DEFAULT_ACCEPT_TYPES, flags));
    if (request.Get() == nullptr) {
        reply.error = WinHttpErrorText(L"WinHttpOpenRequest");
        return reply;
    }
    if (method == L"GET") {
        DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(request.Get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirect,
                         sizeof(redirect));
    }

    const LPCWSTR headerPtr =
        headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str();
    const DWORD headerLen = headers.empty() ? 0 : static_cast<DWORD>(-1);
    const DWORD bodyLen =
        body != nullptr ? static_cast<DWORD>(body->size()) : 0;
    LPVOID bodyPtr = body != nullptr && !body->empty()
                         ? const_cast<char*>(body->data())
                         : nullptr;
    if (!WinHttpSendRequest(request.Get(), headerPtr, headerLen, bodyPtr, bodyLen,
                            bodyLen, 0)) {
        reply.error = WinHttpErrorText(L"WinHttpSendRequest");
        return reply;
    }
    if (!WinHttpReceiveResponse(request.Get(), nullptr)) {
        reply.error = WinHttpErrorText(L"WinHttpReceiveResponse");
        return reply;
    }

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(
            request.Get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
            WINHTTP_NO_HEADER_INDEX)) {
        reply.error = WinHttpErrorText(L"WinHttpQueryHeaders");
        return reply;
    }
    reply.status = status;

    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.Get(), &available)) {
            reply.error = WinHttpErrorText(L"WinHttpQueryDataAvailable");
            return reply;
        }
        if (available == 0) break;
        if (reply.body.size() + available > maxBytes) {
            reply.error = L"The response exceeded the size limit.";
            return reply;
        }
        const std::size_t offset = reply.body.size();
        reply.body.resize(offset + available);
        DWORD read = 0;
        if (!WinHttpReadData(request.Get(), reply.body.data() + offset, available,
                             &read)) {
            reply.body.resize(offset);
            reply.error = WinHttpErrorText(L"WinHttpReadData");
            return reply;
        }
        reply.body.resize(offset + read);
        if (read == 0) break;
    }
    reply.transportOk = true;
    return reply;
}

std::wstring TrimWide(std::wstring value) {
    std::size_t begin = 0;
    std::size_t end = value.size();
    while (begin < end && std::iswspace(value[begin]) != 0) ++begin;
    while (end > begin && std::iswspace(value[end - 1]) != 0) --end;
    return value.substr(begin, end - begin);
}

std::wstring ExtractApiError(const std::string& body, unsigned long status) {
    std::string message;
    bool parsed = false;
    const json::Value root = json::Parse(body, &parsed);
    if (parsed && root.GetType() == json::Type::Object) {
        const json::Value& error = root.Find("error");
        if (error.GetType() == json::Type::Object) {
            message = error.Find("message").AsString();
        } else if (error.GetType() == json::Type::String) {
            message = error.AsString();
        }
        if (message.empty()) message = root.Find("message").AsString();
        if (message.empty()) message = root.Find("msg").AsString();
    }
    std::wstring detail = TrimWide(Utf8ToWide(message));
    if (detail.empty()) {
        std::string snippet = body;
        if (snippet.size() > 240) snippet.resize(240);
        for (char& c : snippet) {
            if (static_cast<unsigned char>(c) < 0x20) c = ' ';
        }
        detail = TrimWide(Utf8ToWide(snippet));
        // Some providers answer with a bare `{}` when they reject the audio
        // itself; "HTTP 400: {}" tells the user nothing.
        if (detail == L"{}" || detail == L"[]") detail.clear();
        if (detail.empty()) detail = L"the server returned no error detail.";
    }
    if (detail.size() > 300) detail = detail.substr(0, 300) + L"...";
    std::wstring result = L"HTTP " + std::to_wstring(status);
    if (!detail.empty()) result += L": " + detail;
    return result;
}

std::wstring BuildAuthHeaders(const EndpointConfig& config, const wchar_t* contentType) {
    std::wstring headers;
    const std::string key = config.apiKey;
    if (!key.empty()) {
        headers += L"Authorization: Bearer ";
        headers += Utf8ToWide(key);
        headers += L"\r\n";
    }
    if (contentType != nullptr) {
        headers += L"Content-Type: ";
        headers += contentType;
        headers += L"\r\n";
    }
    headers += L"Accept: application/json\r\n";
    return headers;
}

void AppendLe16(std::vector<char>& out, std::uint16_t value) {
    out.push_back(static_cast<char>(value & 0xFF));
    out.push_back(static_cast<char>((value >> 8) & 0xFF));
}

void AppendLe32(std::vector<char>& out, std::uint32_t value) {
    out.push_back(static_cast<char>(value & 0xFF));
    out.push_back(static_cast<char>((value >> 8) & 0xFF));
    out.push_back(static_cast<char>((value >> 16) & 0xFF));
    out.push_back(static_cast<char>((value >> 24) & 0xFF));
}

void AppendBytes(std::vector<char>& out, const char* data, std::size_t size) {
    out.insert(out.end(), data, data + size);
}

void AppendString(std::vector<char>& out, const std::string& text) {
    out.insert(out.end(), text.begin(), text.end());
}

std::string Base64EncodeBytes(const char* data, std::size_t size) {
    static const char kTable[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((size + 2) / 3 * 4);
    std::size_t i = 0;
    while (i + 2 < size) {
        const std::uint32_t triple =
            (static_cast<std::uint32_t>(static_cast<unsigned char>(data[i])) << 16) |
            (static_cast<std::uint32_t>(static_cast<unsigned char>(data[i + 1])) << 8) |
            static_cast<std::uint32_t>(static_cast<unsigned char>(data[i + 2]));
        out.push_back(kTable[(triple >> 18) & 0x3F]);
        out.push_back(kTable[(triple >> 12) & 0x3F]);
        out.push_back(kTable[(triple >> 6) & 0x3F]);
        out.push_back(kTable[triple & 0x3F]);
        i += 3;
    }
    if (i < size) {
        const std::uint32_t remaining = static_cast<std::uint32_t>(size - i);
        const std::uint32_t triple =
            (static_cast<std::uint32_t>(static_cast<unsigned char>(data[i])) << 16) |
            (i + 1 < size
                 ? static_cast<std::uint32_t>(
                       static_cast<unsigned char>(data[i + 1])) << 8
                 : 0u);
        out.push_back(kTable[(triple >> 18) & 0x3F]);
        out.push_back(kTable[(triple >> 12) & 0x3F]);
        out.push_back(remaining == 2 ? kTable[(triple >> 6) & 0x3F] : '=');
        out.push_back('=');
    }
    return out;
}

int Base64CharValue(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

std::vector<char> Base64DecodeText(const std::string& text) {
    std::vector<char> out;
    out.reserve(text.size() * 3 / 4);
    std::uint32_t buffer = 0;
    int bits = 0;
    for (char c : text) {
        if (c == '=' || c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
        const int value = Base64CharValue(c);
        if (value < 0) return {};
        buffer = (buffer << 6) | static_cast<std::uint32_t>(value);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((buffer >> bits) & 0xFF));
        }
    }
    return out;
}

bool HasCjkText(const std::wstring& text) {
    for (wchar_t c : text) {
        if ((c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF)) return true;
    }
    return false;
}

std::string DashScopeVoiceForModel(const std::string& model) {
    const std::string lower = ToLowerAscii(model);
    if (lower.find("cosyvoice") != std::string::npos) return "longanyang";
    return "Cherry";
}

} // namespace

std::vector<std::string> ParseModelList(const std::string& body, bool* ok) {
    if (ok) *ok = false;
    bool parsed = false;
    const json::Value root = json::Parse(body, &parsed);
    if (!parsed) return {};

    const json::Array* array = nullptr;
    if (root.GetType() == json::Type::Object) {
        const json::Value& data = root.Find("data");
        if (data.GetType() == json::Type::Array) array = &data.GetArray();
    } else if (root.GetType() == json::Type::Array) {
        array = &root.GetArray();
    }
    if (array == nullptr) return {};

    std::vector<std::string> models;
    for (const json::Value& item : *array) {
        std::string id;
        if (item.GetType() == json::Type::Object) {
            id = item.Find("id").AsString();
            if (id.empty()) id = item.Find("name").AsString();
        } else if (item.GetType() == json::Type::String) {
            id = item.AsString();
        }
        if (!id.empty()) models.push_back(id);
    }
    std::sort(models.begin(), models.end(), [](const std::string& a, const std::string& b) {
        const std::string la = ToLowerAscii(a);
        const std::string lb = ToLowerAscii(b);
        if (la != lb) return la < lb;
        return a < b;
    });
    models.erase(std::unique(models.begin(), models.end()), models.end());
    if (ok) *ok = true;
    return models;
}

ChatParseResult ParseChatResponse(const std::string& body) {
    ChatParseResult result;
    bool ok = false;
    const json::Value root = json::Parse(body, &ok);
    if (!ok || root.GetType() != json::Type::Object) return result;
    const json::Value& choices = root.Find("choices");
    if (choices.GetType() != json::Type::Array || choices.GetArray().empty()) return result;
    const json::Value& first = choices.GetArray().front();
    if (first.GetType() != json::Type::Object) return result;

    const json::Value& finish = first.Find("finish_reason");
    if (finish.GetType() == json::Type::String) {
        result.finishReason = finish.AsString();
    }

    std::wstring text;
    const json::Value& message = first.Find("message");
    if (message.GetType() == json::Type::Object) {
        const json::Value& content = message.Find("content");
        if (content.GetType() == json::Type::String) {
            text = Utf8ToWide(content.AsString());
        } else if (content.GetType() == json::Type::Array) {
            for (const json::Value& part : content.GetArray()) {
                if (part.GetType() == json::Type::String) {
                    text += Utf8ToWide(part.AsString());
                } else if (part.GetType() == json::Type::Object) {
                    const json::Value& partText = part.Find("text");
                    if (partText.GetType() == json::Type::String) {
                        text += Utf8ToWide(partText.AsString());
                    }
                }
            }
        }
        // Thinking models put their scratchpad in reasoning_content (or
        // reasoning). It is not the answer, but its presence explains an
        // otherwise empty message.
        const json::Value& reasoning = message.Find("reasoning_content");
        if (reasoning.GetType() == json::Type::String && !reasoning.AsString().empty()) {
            result.hasReasoning = true;
        }
        const json::Value& reasoningAlt = message.Find("reasoning");
        if (reasoningAlt.GetType() == json::Type::String &&
            !reasoningAlt.AsString().empty()) {
            result.hasReasoning = true;
        }
    }
    if (text.empty()) {
        const json::Value& legacy = first.Find("text");
        if (legacy.GetType() == json::Type::String) {
            text = Utf8ToWide(legacy.AsString());
        }
    }
    result.text = TrimWide(text);
    result.parsed = !result.text.empty();
    return result;
}

std::wstring ParseChatContent(const std::string& body, bool* ok) {
    const ChatParseResult result = ParseChatResponse(body);
    if (ok) *ok = result.parsed;
    return result.text;
}

std::wstring ParseDashScopeAsrText(const std::string& body, bool* ok) {
    if (ok) *ok = false;
    bool parsed = false;
    const json::Value root = json::Parse(body, &parsed);
    if (!parsed || root.GetType() != json::Type::Object) return {};
    const json::Value& output = root.Find("output");
    std::wstring text;
    if (output.GetType() == json::Type::Object) {
        const json::Value& direct = output.Find("text");
        if (direct.GetType() == json::Type::String) {
            text = Utf8ToWide(direct.AsString());
        }
        if (text.empty()) {
            const json::Value& choices = output.Find("choices");
            if (choices.GetType() == json::Type::Array && !choices.GetArray().empty()) {
                const json::Value& message = choices.GetArray().front().Find("message");
                const json::Value& content = message.Find("content");
                if (content.GetType() == json::Type::String) {
                    text = Utf8ToWide(content.AsString());
                } else if (content.GetType() == json::Type::Array) {
                    for (const json::Value& part : content.GetArray()) {
                        if (part.GetType() == json::Type::String) {
                            text += Utf8ToWide(part.AsString());
                        } else if (part.GetType() == json::Type::Object) {
                            const json::Value& partText = part.Find("text");
                            if (partText.GetType() == json::Type::String) {
                                text += Utf8ToWide(partText.AsString());
                            }
                        }
                    }
                }
            }
        }
    }
    text = TrimWide(text);
    if (ok) *ok = !text.empty();
    return text;
}

std::string BuildDashScopeTtsRequestJson(const std::string& model,
                                         const std::wstring& text) {
    json::Value input{json::Object{}};
    input.Set("text", json::Value(WideToUtf8(text)));
    input.Set("voice", json::Value(DashScopeVoiceForModel(model)));
    input.Set("language_type", json::Value(HasCjkText(text) ? "Chinese" : "English"));
    json::Value request{json::Object{}};
    request.Set("model", json::Value(model));
    request.Set("input", input);
    return request.Serialize();
}

std::string BuildDashScopeAsrRequestJson(const std::string& model,
                                         const std::vector<char>& wav) {
    const std::string dataUri =
        "data:audio/wav;base64," + Base64EncodeBytes(wav.data(), wav.size());
    json::Value inputAudio{json::Object{}};
    inputAudio.Set("data", json::Value(dataUri));
    json::Value audioPart{json::Object{}};
    audioPart.Set("type", json::Value("input_audio"));
    audioPart.Set("input_audio", inputAudio);
    json::Value content{json::Array{}};
    content.Add(audioPart);
    json::Value message{json::Object{}};
    message.Set("role", json::Value("user"));
    message.Set("content", content);
    json::Value messages{json::Array{}};
    messages.Add(message);
    json::Value input{json::Object{}};
    input.Set("messages", messages);
    json::Value parameters{json::Object{}};
    parameters.Set("format", json::Value("wav"));
    parameters.Set("sample_rate", json::Value(16000));
    json::Value request{json::Object{}};
    request.Set("model", json::Value(model));
    request.Set("input", input);
    request.Set("parameters", parameters);
    return request.Serialize();
}

TranscriptionResult ParseTranscriptionResponse(const std::string& body) {
    TranscriptionResult result;
    bool parsed = false;
    const json::Value root = json::Parse(body, &parsed);
    if (!parsed || root.GetType() != json::Type::Object) {
        result.error = L"The transcription response was not valid JSON.";
        return result;
    }
    const json::Value& text = root.Find("text");
    if (text.GetType() == json::Type::String) {
        result.text = TrimWide(Utf8ToWide(text.AsString()));
    }
    const json::Value& segments = root.Find("segments");
    if (segments.GetType() == json::Type::Array) {
        for (const json::Value& item : segments.GetArray()) {
            if (item.GetType() != json::Type::Object) continue;
            TranscriptionSegment segment;
            segment.startSeconds = item.Find("start").AsNumber(0.0);
            segment.endSeconds = item.Find("end").AsNumber(0.0);
            const json::Value& segText = item.Find("text");
            if (segText.GetType() == json::Type::String) {
                segment.text = TrimWide(Utf8ToWide(segText.AsString()));
            }
            if (!segment.text.empty()) result.segments.push_back(std::move(segment));
        }
    }
    if (result.text.empty() && !result.segments.empty()) {
        for (const TranscriptionSegment& segment : result.segments) {
            if (!result.text.empty()) result.text += L" ";
            result.text += segment.text;
        }
    }
    result.ok = !result.text.empty() || !result.segments.empty();
    if (!result.ok) result.error = L"The transcription response contained no text.";
    return result;
}

std::vector<char> BuildWavFromPcm16Mono(const char* pcm, std::size_t bytes,
                                        std::uint32_t sampleRate) {
    std::vector<char> wav;
    if (pcm == nullptr || bytes == 0 || sampleRate == 0) return wav;
    wav.reserve(44 + bytes);
    const std::uint32_t dataSize = static_cast<std::uint32_t>(bytes);
    const std::uint16_t channels = 1;
    const std::uint16_t bitsPerSample = 16;
    const std::uint16_t blockAlign = static_cast<std::uint16_t>(channels * bitsPerSample / 8);
    const std::uint32_t byteRate = sampleRate * blockAlign;
    AppendBytes(wav, "RIFF", 4);
    AppendLe32(wav, 36 + dataSize);
    AppendBytes(wav, "WAVE", 4);
    AppendBytes(wav, "fmt ", 4);
    AppendLe32(wav, 16);
    AppendLe16(wav, 1); // PCM
    AppendLe16(wav, channels);
    AppendLe32(wav, sampleRate);
    AppendLe32(wav, byteRate);
    AppendLe16(wav, blockAlign);
    AppendLe16(wav, bitsPerSample);
    AppendBytes(wav, "data", 4);
    AppendLe32(wav, dataSize);
    AppendBytes(wav, pcm, bytes);
    return wav;
}

namespace {

// A block is digital silence when it is both quiet overall and nearly free of
// speech-level samples. Thresholds are in full-scale 16-bit counts: 60 is
// about -55 dBFS, so even quiet speech stays far above it.
constexpr double kSilentRmsThreshold = 60.0;
constexpr double kSilentLoudShare = 0.0005; // 0.05% of samples at/above 500

// A one-second window looks like speech when its RMS reaches -41 dBFS or at
// least 10% of its samples are at speech level. A 0.2 s click (RMS ~250,
// ~3.5% loud) does not qualify, so it cannot pin the silent tail in place.
constexpr double kSpeechWindowRmsThreshold = 300.0;
constexpr double kSpeechWindowLoudShare = 0.10;

} // namespace

Pcm16Level MeasurePcm16(const char* pcm, std::size_t bytes) {
    Pcm16Level level;
    if (pcm == nullptr) return level;
    const std::size_t samples = bytes / sizeof(std::int16_t);
    if (samples == 0) return level;
    double sumSquares = 0.0;
    std::size_t loud = 0;
    for (std::size_t i = 0; i < samples; ++i) {
        std::int16_t sample = 0;
        std::memcpy(&sample, pcm + i * sizeof(std::int16_t), sizeof(sample));
        const double value = static_cast<double>(sample);
        sumSquares += value * value;
        if (sample >= kLoudSampleThreshold || sample <= -kLoudSampleThreshold) ++loud;
    }
    level.rms = std::sqrt(sumSquares / static_cast<double>(samples));
    level.loudShare = static_cast<double>(loud) / static_cast<double>(samples);
    return level;
}

bool IsSilentPcm16(const char* pcm, std::size_t bytes) {
    const Pcm16Level level = MeasurePcm16(pcm, bytes);
    return level.rms < kSilentRmsThreshold || level.loudShare < kSilentLoudShare;
}

bool IsSpeechWindowPcm16(const char* pcm, std::size_t bytes) {
    const Pcm16Level level = MeasurePcm16(pcm, bytes);
    return level.rms >= kSpeechWindowRmsThreshold ||
           level.loudShare >= kSpeechWindowLoudShare;
}

std::vector<std::wstring> SplitPlainTextIntoCues(const std::wstring& text, bool chinese) {
    std::vector<std::wstring> cues;
    std::wstring current;
    const std::size_t maxLength = chinese ? 60 : 120;
    auto flush = [&]() {
        const std::wstring trimmed = TrimWide(current);
        if (!trimmed.empty()) cues.push_back(trimmed);
        current.clear();
    };
    for (std::size_t i = 0; i < text.size(); ++i) {
        const wchar_t c = text[i];
        if (c == L'\r') continue;
        if (c == L'\n') {
            flush();
            continue;
        }
        current.push_back(c);
        bool sentenceEnd = c == L'。' || c == L'！' || c == L'？' || c == L'；' ||
                           c == L'!' || c == L'?' || c == L';';
        if (c == L'.' || c == L':') {
            const bool nextIsSpace = i + 1 >= text.size() || text[i + 1] == L' ' ||
                                     text[i + 1] == L'\t' || text[i + 1] == L'\n';
            sentenceEnd = nextIsSpace;
        }
        if (sentenceEnd || current.size() >= maxLength) flush();
    }
    flush();
    return cues;
}

std::string BuildMultipartTranscriptionBody(const std::string& boundary,
                                            const std::string& model,
                                            const std::string& filename,
                                            const std::string& language,
                                            const std::string& responseFormat,
                                            const std::vector<char>& wav) {
    std::vector<char> body;
    body.reserve(wav.size() + 1024);
    const std::string dash = "--" + boundary + "\r\n";
    auto addField = [&](const char* name, const std::string& value) {
        AppendString(body, dash);
        AppendString(body, "Content-Disposition: form-data; name=\"");
        AppendString(body, name);
        AppendString(body, "\"\r\n\r\n");
        AppendString(body, value);
        AppendString(body, "\r\n");
    };
    addField("model", model);
    if (!responseFormat.empty()) addField("response_format", responseFormat);
    if (!language.empty()) addField("language", language);
    AppendString(body, dash);
    AppendString(body, "Content-Disposition: form-data; name=\"file\"; filename=\"");
    AppendString(body, filename.empty() ? "audio.wav" : filename);
    AppendString(body, "\"\r\nContent-Type: audio/wav\r\n\r\n");
    AppendBytes(body, wav.data(), wav.size());
    AppendString(body, "\r\n--");
    AppendString(body, boundary);
    AppendString(body, "--\r\n");
    return std::string(body.begin(), body.end());
}

ModelListResult ListModels(const EndpointConfig& config) {
    ModelListResult result;
    const std::string url = ModelsUrl(config.endpoint);
    if (url.empty()) {
        result.error = L"The endpoint is empty.";
        return result;
    }
    const std::wstring headers = BuildAuthHeaders(config, nullptr);
    const HttpReply reply =
        HttpRequest(L"GET", Utf8ToWide(url), headers, nullptr, 20000, 8u * 1024u * 1024u);
    if (!reply.transportOk) {
        result.error = reply.error;
        return result;
    }
    result.status = reply.status;
    if (reply.status != 200) {
        result.error = ExtractApiError(reply.body, reply.status);
        return result;
    }
    bool parsed = false;
    result.models = ParseModelList(reply.body, &parsed);
    if (!parsed) {
        result.error = L"The model list response was malformed.";
        return result;
    }
    result.ok = true;
    return result;
}

ChatResult ChatCompletion(const EndpointConfig& config, const std::string& model,
                          const std::string& systemPrompt, const std::string& userPrompt,
                          double temperature, int maxTokens, int timeoutMs,
                          bool allowThinking) {
    ChatResult result;
    const std::string url = ChatCompletionsUrl(config.endpoint);
    if (url.empty()) {
        result.error = L"The endpoint is empty.";
        return result;
    }
    // DashScope's compatible-mode understands enable_thinking for hybrid
    // reasoning models (deepseek-*, qwen3-*, ...). Other OpenAI-compatible
    // providers reject unknown fields, so the flag is scoped to DashScope.
    const bool disableThinking = !allowThinking && IsDashScopeEndpoint(config.endpoint);
    const std::wstring headers = BuildAuthHeaders(config, L"application/json");

    // Reasoning models count hidden reasoning tokens against max_tokens, so a
    // dense prompt can return finish_reason=length with empty content. Retry
    // with a doubled budget (up to 8192) before giving up.
    constexpr int kMaxRetryTokens = 8192;
    int budget = maxTokens;
    for (int attempt = 0; attempt < 3; ++attempt) {
        const std::string body = BuildChatRequestJson(model, systemPrompt, userPrompt,
                                                      temperature, budget, disableThinking);
        const HttpReply reply = HttpRequest(L"POST", Utf8ToWide(url), headers, &body,
                                            timeoutMs, 4u * 1024u * 1024u);
        if (!reply.transportOk) {
            result.error = reply.error;
            return result;
        }
        result.status = reply.status;
        if (reply.status != 200) {
            result.error = ExtractApiError(reply.body, reply.status);
            return result;
        }
        const ChatParseResult parsed = ParseChatResponse(reply.body);
        result.finishReason = parsed.finishReason;
        result.hadReasoning = parsed.hasReasoning;
        if (parsed.parsed) {
            result.text = parsed.text;
            result.ok = true;
            return result;
        }
        const bool truncated = parsed.finishReason == "length";
        if (!truncated || budget <= 0 || budget >= kMaxRetryTokens) break;
        budget = std::min(kMaxRetryTokens, budget * 2);
    }
    if (result.hadReasoning) {
        result.error = L"The model spent its output budget on reasoning and returned no "
                       L"answer. Turn off thinking or raise the token limit.";
    } else if (result.finishReason == "length") {
        result.error = L"The response hit the token limit before returning any text.";
    } else {
        result.error = L"The chat response contained no text.";
    }
    return result;
}

TranscriptionResult TranscribeAudio(const EndpointConfig& config,
                                    const std::string& model,
                                    const std::vector<char>& wav,
                                    const std::string& filename,
                                    const std::string& language) {
    if (IsDashScopeEndpoint(config.endpoint)) {
        TranscriptionResult result;
        const std::string nativeUrl = DashScopeNativeUrl(config.endpoint);
        if (nativeUrl.empty()) {
            result.error = L"The DashScope endpoint is invalid.";
            return result;
        }
        const std::string body = BuildDashScopeAsrRequestJson(model, wav);
        std::wstring headers;
        if (!config.apiKey.empty()) {
            headers += L"Authorization: Bearer " + Utf8ToWide(config.apiKey) + L"\r\n";
        }
        headers += L"Content-Type: application/json\r\nAccept: application/json\r\n";
        headers += L"X-DashScope-SSE: disable\r\n";
        const HttpReply reply = HttpRequest(L"POST", Utf8ToWide(nativeUrl), headers,
                                            &body, 300000, 16u * 1024u * 1024u);
        if (!reply.transportOk) {
            result.error = reply.error;
            return result;
        }
        result.status = reply.status;
        if (reply.status != 200) {
            result.error = ExtractApiError(reply.body, reply.status);
            return result;
        }
        bool parsed = false;
        result.text = ParseDashScopeAsrText(reply.body, &parsed);
        if (!parsed || result.text.empty()) {
            const json::Value root = json::Parse(reply.body);
            const std::string message =
                root.GetType() == json::Type::Object
                    ? root.Find("message").AsString()
                    : std::string();
            result.error = message.empty() ? L"The transcription response contained no text."
                                           : Utf8ToWide(message);
            result.ok = false;
            return result;
        }
        result.ok = true;
        return result;
    }
    const std::string url = TranscriptionsUrl(config.endpoint);
    auto attempt = [&](const char* responseFormat) {
        TranscriptionResult result;
        if (url.empty()) {
            result.error = L"The endpoint is empty.";
            return result;
        }
        wchar_t boundaryBuffer[64] = {};
        std::swprintf(boundaryBuffer, sizeof(boundaryBuffer) / sizeof(boundaryBuffer[0]),
                      L"----MeetRecBoundary%llX",
                      static_cast<unsigned long long>(GetTickCount64()));
        const std::string boundary = WideToUtf8(boundaryBuffer);
        const std::string body = BuildMultipartTranscriptionBody(
            boundary, model, filename, language, responseFormat, wav);
        const std::wstring contentType =
            L"multipart/form-data; boundary=" + Utf8ToWide(boundary);
        std::wstring headers;
        if (!config.apiKey.empty()) {
            headers += L"Authorization: Bearer " + Utf8ToWide(config.apiKey) + L"\r\n";
        }
        headers += L"Content-Type: " + contentType + L"\r\n";
        headers += L"Accept: application/json\r\n";
        const HttpReply reply = HttpRequest(L"POST", Utf8ToWide(url), headers, &body,
                                            180000, 16u * 1024u * 1024u);
        if (!reply.transportOk) {
            result.error = reply.error;
            return result;
        }
        result.status = reply.status;
        if (reply.status != 200) {
            result.error = ExtractApiError(reply.body, reply.status);
            return result;
        }
        TranscriptionResult parsed = ParseTranscriptionResponse(reply.body);
        parsed.status = reply.status;
        return parsed;
    };

    TranscriptionResult result = attempt("verbose_json");
    if (!result.ok && (result.status == 400 || result.status == 422)) {
        TranscriptionResult fallback = attempt("json");
        if (fallback.ok) return fallback;
    }
    return result;
}

SpeechResult SynthesizeSpeech(const EndpointConfig& config, const std::string& model,
                              const std::wstring& text, const std::string& voice) {
    SpeechResult result;
    if (IsDashScopeEndpoint(config.endpoint)) {
        const std::string nativeUrl = DashScopeNativeUrl(config.endpoint);
        if (nativeUrl.empty()) {
            result.error = L"The DashScope endpoint is invalid.";
            return result;
        }
        const std::string body = BuildDashScopeTtsRequestJson(model, text);
        const std::wstring headers = BuildAuthHeaders(config, L"application/json");
        const HttpReply reply = HttpRequest(L"POST", Utf8ToWide(nativeUrl), headers,
                                            &body, 120000, 8u * 1024u * 1024u);
        if (!reply.transportOk) {
            result.error = reply.error;
            return result;
        }
        result.status = reply.status;
        if (reply.status != 200) {
            result.error = ExtractApiError(reply.body, reply.status);
            return result;
        }
        bool parsed = false;
        const json::Value root = json::Parse(reply.body, &parsed);
        if (!parsed || root.GetType() != json::Type::Object) {
            result.error = L"The DashScope speech response was malformed.";
            return result;
        }
        const json::Value& audio = root.Find("output").Find("audio");
        if (audio.GetType() == json::Type::Object) {
            const json::Value& data = audio.Find("data");
            if (data.GetType() == json::Type::String && !data.AsString().empty()) {
                result.audio = Base64DecodeText(data.AsString());
            }
            const json::Value& audioUrl = audio.Find("url");
            if (result.audio.empty() && audioUrl.GetType() == json::Type::String &&
                !audioUrl.AsString().empty()) {
                const HttpReply download =
                    HttpRequest(L"GET", Utf8ToWide(audioUrl.AsString()), L"", nullptr,
                                60000, 32u * 1024u * 1024u);
                if (!download.transportOk) {
                    result.error = download.error;
                    return result;
                }
                if (download.status != 200) {
                    result.error =
                        L"HTTP " + std::to_wstring(download.status) +
                        L" while downloading the synthesized audio.";
                    return result;
                }
                result.audio.assign(download.body.begin(), download.body.end());
            }
        }
        result.ok = !result.audio.empty();
        if (!result.ok) {
            const std::string message = root.Find("message").AsString();
            result.error = message.empty() ? L"The speech response contained no audio."
                                           : Utf8ToWide(message);
        }
        return result;
    }
    const std::string url = SpeechUrl(config.endpoint);
    if (url.empty()) {
        result.error = L"The endpoint is empty.";
        return result;
    }
    json::Value request{json::Object{}};
    request.Set("model", json::Value(model));
    request.Set("input", json::Value(WideToUtf8(text)));
    request.Set("voice", json::Value(voice));
    request.Set("response_format", json::Value("wav"));
    const std::string body = request.Serialize();
    const std::wstring headers = BuildAuthHeaders(config, L"application/json");
    const HttpReply reply = HttpRequest(L"POST", Utf8ToWide(url), headers, &body,
                                        120000, 32u * 1024u * 1024u);
    if (!reply.transportOk) {
        result.error = reply.error;
        return result;
    }
    result.status = reply.status;
    if (reply.status != 200) {
        result.error = ExtractApiError(reply.body, reply.status);
        return result;
    }
    result.audio.assign(reply.body.begin(), reply.body.end());
    result.ok = !result.audio.empty();
    if (!result.ok) result.error = L"The speech response was empty.";
    return result;
}

} // namespace vsr::ai
