#include "AiClient.h"

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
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

std::wstring ParseChatContent(const std::string& body, bool* ok) {
    if (ok) *ok = false;
    bool parsed = false;
    const json::Value root = json::Parse(body, &parsed);
    if (!parsed || root.GetType() != json::Type::Object) return {};
    const json::Value& choices = root.Find("choices");
    if (choices.GetType() != json::Type::Array || choices.GetArray().empty()) return {};
    const json::Value& first = choices.GetArray().front();
    if (first.GetType() != json::Type::Object) return {};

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
    }
    if (text.empty()) {
        const json::Value& legacy = first.Find("text");
        if (legacy.GetType() == json::Type::String) {
            text = Utf8ToWide(legacy.AsString());
        }
    }
    text = TrimWide(text);
    if (ok) *ok = !text.empty();
    return text;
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
                          double temperature, int maxTokens, int timeoutMs) {
    ChatResult result;
    const std::string url = ChatCompletionsUrl(config.endpoint);
    if (url.empty()) {
        result.error = L"The endpoint is empty.";
        return result;
    }
    json::Value messages{json::Array{}};
    {
        json::Value system{json::Object{}};
        system.Set("role", json::Value("system"));
        system.Set("content", json::Value(systemPrompt));
        messages.Add(system);
        json::Value user{json::Object{}};
        user.Set("role", json::Value("user"));
        user.Set("content", json::Value(userPrompt));
        messages.Add(user);
    }
    json::Value request{json::Object{}};
    request.Set("model", json::Value(model));
    request.Set("messages", messages);
    request.Set("temperature", json::Value(temperature));
    request.Set("stream", json::Value(false));
    if (maxTokens > 0) request.Set("max_tokens", json::Value(maxTokens));
    const std::string body = request.Serialize();

    const std::wstring headers =
        BuildAuthHeaders(config, L"application/json");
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
    bool parsed = false;
    result.text = ParseChatContent(reply.body, &parsed);
    if (!parsed) {
        result.error = L"The chat response contained no text.";
        return result;
    }
    result.ok = true;
    return result;
}

TranscriptionResult TranscribeAudio(const EndpointConfig& config,
                                    const std::string& model,
                                    const std::vector<char>& wav,
                                    const std::string& filename,
                                    const std::string& language) {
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
