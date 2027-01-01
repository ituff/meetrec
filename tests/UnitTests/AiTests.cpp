// AI configuration tests: provider presets, endpoint/URL helpers, model-role
// validation, local/cloud readiness, and response parsing (no network access).
#include "TestFramework.h"

#include <Application/AiClient.h>
#include <Application/AiConfig.h>
#include <Infrastructure/Settings.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace vsr;
using namespace vsr::ai;

namespace {

std::vector<char> MakePcm16(const std::vector<std::int16_t>& samples) {
    std::vector<char> bytes(samples.size() * sizeof(std::int16_t));
    if (!samples.empty()) {
        std::memcpy(bytes.data(), samples.data(), bytes.size());
    }
    return bytes;
}

} // namespace

VSR_TEST(AiConfig, ProviderPresetsCoverMainstream) {
    const std::vector<ProviderPreset>& presets = ProviderPresets();
    VSR_CHECK(presets.size() >= 10u);
    const ProviderPreset* openai = FindProvider("openai");
    VSR_CHECK(openai != nullptr);
    VSR_CHECK_EQ(std::string(openai->endpoint), std::string("https://api.openai.com/v1"));
    VSR_CHECK(FindProvider("deepseek") != nullptr);
    VSR_CHECK(FindProvider("dashscope") != nullptr);
    VSR_CHECK(FindProvider("zhipu") != nullptr);
    VSR_CHECK(FindProvider("moonshot") != nullptr);
    VSR_CHECK(FindProvider("siliconflow") != nullptr);
    VSR_CHECK(FindProvider("openrouter") != nullptr);
    VSR_CHECK(FindProvider("ollama") != nullptr);
    VSR_CHECK(FindProvider("custom") != nullptr);
    VSR_CHECK(FindProvider("missing") == nullptr);
    VSR_CHECK(ProviderRequiresKey("openai"));
    VSR_CHECK(!ProviderRequiresKey("ollama"));
    VSR_CHECK(!ProviderRequiresKey("custom"));
}

VSR_TEST(AiConfig, NormalizeEndpointTrimsAndAddsScheme) {
    VSR_CHECK_EQ(NormalizeEndpoint("  https://api.openai.com/v1/ "),
                 std::string("https://api.openai.com/v1"));
    VSR_CHECK_EQ(NormalizeEndpoint("api.deepseek.com/v1"),
                 std::string("https://api.deepseek.com/v1"));
    VSR_CHECK_EQ(NormalizeEndpoint("localhost:11434/v1/"),
                 std::string("http://localhost:11434/v1"));
    VSR_CHECK_EQ(NormalizeEndpoint("http://127.0.0.1:8080/v1/"),
                 std::string("http://127.0.0.1:8080/v1"));
    VSR_CHECK(NormalizeEndpoint("   ").empty());
}

VSR_TEST(AiConfig, UrlBuilders) {
    VSR_CHECK_EQ(ModelsUrl("https://api.openai.com/v1/"),
                 std::string("https://api.openai.com/v1/models"));
    VSR_CHECK_EQ(ChatCompletionsUrl("https://api.openai.com/v1"),
                 std::string("https://api.openai.com/v1/chat/completions"));
    VSR_CHECK_EQ(TranscriptionsUrl("https://api.openai.com/v1"),
                 std::string("https://api.openai.com/v1/audio/transcriptions"));
    VSR_CHECK_EQ(SpeechUrl("https://api.openai.com/v1"),
                 std::string("https://api.openai.com/v1/audio/speech"));
    VSR_CHECK(ModelsUrl("").empty());
}

VSR_TEST(AiConfig, SpeechToTextModelValidation) {
    VSR_CHECK(ValidateModel(ModelRole::SpeechToText, "whisper-1").valid);
    VSR_CHECK(ValidateModel(ModelRole::SpeechToText, "gpt-4o-transcribe").valid);
    VSR_CHECK(ValidateModel(ModelRole::SpeechToText, "gpt-4o-mini-transcribe").valid);
    VSR_CHECK(ValidateModel(ModelRole::SpeechToText, "whisper-large-v3-turbo").valid);
    VSR_CHECK(ValidateModel(ModelRole::SpeechToText, "FunAudioLLM/SenseVoiceSmall").valid);
    VSR_CHECK(ValidateModel(ModelRole::SpeechToText, "qwen3-asr-flash").valid);
    VSR_CHECK(ValidateModel(ModelRole::SpeechToText, "paraformer-v2").valid);
    VSR_CHECK(!ValidateModel(ModelRole::SpeechToText, "gpt-4o").valid);
    VSR_CHECK(!ValidateModel(ModelRole::SpeechToText, "tts-1").valid);
    VSR_CHECK(!ValidateModel(ModelRole::SpeechToText, "text-embedding-3-small").valid);
    VSR_CHECK(!ValidateModel(ModelRole::SpeechToText, "").valid);
    const ModelValidation invalid = ValidateModel(ModelRole::SpeechToText, "gpt-4o");
    VSR_CHECK_EQ(std::string(invalid.reason), std::string("not-transcription"));
}

VSR_TEST(AiConfig, TtsModelValidation) {
    VSR_CHECK(ValidateModel(ModelRole::TextToSpeech, "tts-1").valid);
    VSR_CHECK(ValidateModel(ModelRole::TextToSpeech, "tts-1-hd").valid);
    VSR_CHECK(ValidateModel(ModelRole::TextToSpeech, "gpt-4o-mini-tts").valid);
    VSR_CHECK(ValidateModel(ModelRole::TextToSpeech, "cosyvoice-v2").valid);
    VSR_CHECK(ValidateModel(ModelRole::TextToSpeech, "FunAudioLLM/CosyVoice2-0.5B").valid);
    VSR_CHECK(!ValidateModel(ModelRole::TextToSpeech, "speech-to-text").valid);
    VSR_CHECK(!ValidateModel(ModelRole::TextToSpeech, "whisper-1").valid);
    VSR_CHECK(!ValidateModel(ModelRole::TextToSpeech, "gpt-4o").valid);
    VSR_CHECK(!ValidateModel(ModelRole::TextToSpeech, "").valid);
    const ModelValidation invalid = ValidateModel(ModelRole::TextToSpeech, "gpt-4o");
    VSR_CHECK_EQ(std::string(invalid.reason), std::string("not-tts"));
}

VSR_TEST(AiConfig, ChatModelValidation) {
    VSR_CHECK(ValidateModel(ModelRole::Summary, "gpt-4o").valid);
    VSR_CHECK(ValidateModel(ModelRole::Summary, "deepseek-chat").valid);
    VSR_CHECK(ValidateModel(ModelRole::Translation, "qwen-max").valid);
    VSR_CHECK(!ValidateModel(ModelRole::Summary, "text-embedding-3-small").valid);
    VSR_CHECK(!ValidateModel(ModelRole::Summary, "whisper-1").valid);
    VSR_CHECK(!ValidateModel(ModelRole::Summary, "tts-1").valid);
    const ModelValidation invalid = ValidateModel(ModelRole::Summary, "text-embedding-3-small");
    VSR_CHECK_EQ(std::string(invalid.reason), std::string("not-chat"));
}

VSR_TEST(AiConfig, FilterModelsForRole) {
    const std::vector<std::string> models = {
        "gpt-4o", "gpt-4o-mini-tts", "gpt-4o-transcribe", "tts-1",
        "whisper-1", "text-embedding-3-small"};
    const std::vector<std::string> stt = FilterModelsForRole(ModelRole::SpeechToText, models);
    VSR_CHECK_EQ(stt.size(), 2u);
    VSR_CHECK_EQ(stt[0], std::string("gpt-4o-transcribe"));
    VSR_CHECK_EQ(stt[1], std::string("whisper-1"));
    const std::vector<std::string> tts = FilterModelsForRole(ModelRole::TextToSpeech, models);
    VSR_CHECK_EQ(tts.size(), 2u);
    VSR_CHECK_EQ(tts[0], std::string("gpt-4o-mini-tts"));
    VSR_CHECK_EQ(tts[1], std::string("tts-1"));
    const std::vector<std::string> chat = FilterModelsForRole(ModelRole::Summary, models);
    VSR_CHECK_EQ(chat.size(), 1u);
    VSR_CHECK_EQ(chat[0], std::string("gpt-4o"));
}

VSR_TEST(AiConfig, ReadinessLocalAndCloud) {
    Settings s;
    VSR_CHECK(CheckSpeechToText(s, false) == Readiness::LocalModelMissing);
    VSR_CHECK(CheckSpeechToText(s, true) == Readiness::Ready);

    s.aiSpeechToTextSource = "cloud";
    VSR_CHECK(CheckSpeechToText(s, true) == Readiness::CloudModelMissing);
    s.aiSpeechToTextModel = "gpt-4o";
    VSR_CHECK(CheckSpeechToText(s, true) == Readiness::CloudModelInvalid);
    s.aiSpeechToTextModel = "whisper-1";
    s.aiEndpoint.clear();
    VSR_CHECK(CheckSpeechToText(s, true) == Readiness::CloudEndpointMissing);
    s.aiEndpoint = "https://api.openai.com/v1";
    VSR_CHECK(CheckSpeechToText(s, true) == Readiness::CloudKeyMissing);
    s.aiApiKey = "sk-test";
    VSR_CHECK(CheckSpeechToText(s, true) == Readiness::Ready);

    VSR_CHECK(CheckTextToSpeech(s, false) == Readiness::LocalEngineMissing);
    VSR_CHECK(CheckTextToSpeech(s, true) == Readiness::Ready);
    s.aiTtsSource = "cloud";
    VSR_CHECK(CheckTextToSpeech(s, false) == Readiness::CloudModelMissing);
    s.aiTtsModel = "whisper-1";
    VSR_CHECK(CheckTextToSpeech(s, false) == Readiness::CloudModelInvalid);
    s.aiTtsModel = "tts-1";
    VSR_CHECK(CheckTextToSpeech(s, false) == Readiness::Ready);

    VSR_CHECK(CheckChatModel(s, ModelRole::Summary, "") == Readiness::Disabled);
    VSR_CHECK(CheckChatModel(s, ModelRole::Summary, "gpt-4o") == Readiness::Ready);
    VSR_CHECK(CheckChatModel(s, ModelRole::Summary, "text-embedding-3-small") ==
              Readiness::CloudModelInvalid);
    s.aiApiKey.clear();
    VSR_CHECK(CheckChatModel(s, ModelRole::Summary, "gpt-4o") == Readiness::CloudKeyMissing);
}

VSR_TEST(AiConfig, LocalTtsAndOllamaReadiness) {
    Settings s;
    s.aiTtsSource = "local";
    VSR_CHECK(CheckTextToSpeech(s, false) == Readiness::LocalEngineMissing);
    VSR_CHECK(CheckTextToSpeech(s, true) == Readiness::Ready);

    Settings ollama;
    ollama.aiProvider = "ollama";
    ollama.aiEndpoint = "http://localhost:11434/v1";
    ollama.aiSpeechToTextSource = "cloud";
    ollama.aiSpeechToTextModel = "whisper-large-v3";
    VSR_CHECK(CheckSpeechToText(ollama, false) == Readiness::Ready);
    ollama.aiSummaryModel = "llama3.1";
    VSR_CHECK(CheckChatModel(ollama, ModelRole::Summary, ollama.aiSummaryModel) ==
              Readiness::Ready);
}

VSR_TEST(AiClient, ParsesModelListSortedAndDeduplicated) {
    const std::string body =
        R"({"object":"list","data":[{"id":"whisper-1"},{"id":"gpt-4o"},{"id":"gpt-4o"},{"id":"tts-1"}]})";
    bool ok = false;
    const std::vector<std::string> models = ParseModelList(body, &ok);
    VSR_CHECK(ok);
    VSR_CHECK_EQ(models.size(), 3u);
    VSR_CHECK_EQ(models[0], std::string("gpt-4o"));
    VSR_CHECK_EQ(models[1], std::string("tts-1"));
    VSR_CHECK_EQ(models[2], std::string("whisper-1"));
    ok = true;
    ParseModelList("not json", &ok);
    VSR_CHECK(!ok);
}

VSR_TEST(AiClient, ParsesChatContent) {
    bool ok = false;
    const std::wstring text = ParseChatContent(
        R"({"choices":[{"message":{"role":"assistant","content":"  hello world  "}}]})", &ok);
    VSR_CHECK(ok);
    VSR_CHECK_EQ(text, std::wstring(L"hello world"));
    const std::wstring parts = ParseChatContent(
        R"({"choices":[{"message":{"content":[{"type":"text","text":"a"},{"type":"text","text":"b"}]}}]})",
        &ok);
    VSR_CHECK(ok);
    VSR_CHECK_EQ(parts, std::wstring(L"ab"));
    ok = true;
    ParseChatContent(R"({"choices":[]})", &ok);
    VSR_CHECK(!ok);
}

VSR_TEST(AiClient, ParsesTranscriptionResponses) {
    const TranscriptionResult verbose = ParseTranscriptionResponse(
        R"({"task":"transcribe","text":"hello world","segments":[{"start":0.0,"end":1.5,"text":"hello"},{"start":1.5,"end":3.0,"text":"world"}]})");
    VSR_CHECK(verbose.ok);
    VSR_CHECK_EQ(verbose.segments.size(), 2u);
    VSR_CHECK_EQ(verbose.segments[0].text, std::wstring(L"hello"));
    VSR_CHECK(verbose.segments[1].endSeconds > 2.9);
    const TranscriptionResult plain = ParseTranscriptionResponse(R"({"text":"just text"})");
    VSR_CHECK(plain.ok);
    VSR_CHECK(plain.segments.empty());
    VSR_CHECK_EQ(plain.text, std::wstring(L"just text"));
}

VSR_TEST(AiClient, BuildsWavHeaderAndMultipart) {
    const std::vector<char> pcm = {1, 0, 2, 0, 3, 0, 4, 0};
    const std::vector<char> wav = BuildWavFromPcm16Mono(pcm.data(), pcm.size(), 16000);
    VSR_CHECK_EQ(wav.size(), 44u + pcm.size());
    VSR_CHECK_EQ(std::string(wav.data(), 4), std::string("RIFF"));
    VSR_CHECK_EQ(std::string(wav.data() + 8, 4), std::string("WAVE"));
    VSR_CHECK_EQ(std::string(wav.data() + 36, 4), std::string("data"));
    const std::string multipart = BuildMultipartTranscriptionBody(
        "BOUNDARY", "whisper-1", "audio.wav", "zh", "verbose_json", wav);
    VSR_CHECK(multipart.find("name=\"model\"") != std::string::npos);
    VSR_CHECK(multipart.find("whisper-1") != std::string::npos);
    VSR_CHECK(multipart.find("name=\"response_format\"") != std::string::npos);
    VSR_CHECK(multipart.find("name=\"language\"") != std::string::npos);
    VSR_CHECK(multipart.find("filename=\"audio.wav\"") != std::string::npos);
    VSR_CHECK(multipart.find("--BOUNDARY--") != std::string::npos);
}

VSR_TEST(AiClient, DetectsSilentAndSpeechChunks) {
    // Digital silence is both "not speech" and a silent chunk.
    const std::vector<char> zeros = MakePcm16(std::vector<std::int16_t>(16000, 0));
    VSR_CHECK(IsSilentPcm16(zeros.data(), zeros.size()));
    VSR_CHECK(!IsSpeechWindowPcm16(zeros.data(), zeros.size()));

    // One second of speech-level audio.
    std::vector<std::int16_t> speech(16000);
    for (std::size_t i = 0; i < speech.size(); ++i) {
        speech[i] = (i % 2 == 0) ? 2000 : -2000;
    }
    const std::vector<char> loud = MakePcm16(speech);
    VSR_CHECK(!IsSilentPcm16(loud.data(), loud.size()));
    VSR_CHECK(IsSpeechWindowPcm16(loud.data(), loud.size()));

    // A short click in a silent second: not a speech window, yet not digital
    // silence at chunk level either (the chunk skip uses the stricter test).
    std::vector<std::int16_t> click(16000, 0);
    for (std::size_t i = 0; i < 565; ++i) click[i] = 1300;
    const std::vector<char> clicked = MakePcm16(click);
    VSR_CHECK(!IsSpeechWindowPcm16(clicked.data(), clicked.size()));
    VSR_CHECK(!IsSilentPcm16(clicked.data(), clicked.size()));
    VSR_CHECK(MeasurePcm16(nullptr, 0).rms == 0.0);
}

VSR_TEST(AiClient, SilentTailChunkCountsAsSilence) {
    // 86.4 s of digital silence plus the same 0.18 s click seen at the end of
    // the recording whose last chunk DashScope rejected with HTTP 400.
    std::vector<std::int16_t> tail(static_cast<std::size_t>(86.4 * 16000), 0);
    for (std::size_t i = 0; i < 565; ++i) tail[tail.size() - 565 + i] = 1300;
    const std::vector<char> bytes = MakePcm16(tail);
    const Pcm16Level level = MeasurePcm16(bytes.data(), bytes.size());
    VSR_CHECK(level.rms < 60.0);
    VSR_CHECK(IsSilentPcm16(bytes.data(), bytes.size()));
}

VSR_TEST(AiClient, SplitsPlainTextIntoCues) {
    const std::vector<std::wstring> zh = SplitPlainTextIntoCues(
        L"第一句话。第二句话！第三句话？", true);
    VSR_CHECK_EQ(zh.size(), 3u);
    VSR_CHECK_EQ(zh[0], std::wstring(L"第一句话。"));
    const std::vector<std::wstring> en = SplitPlainTextIntoCues(
        L"First sentence. Second sentence! Third?", false);
    VSR_CHECK_EQ(en.size(), 3u);
    VSR_CHECK_EQ(en[0], std::wstring(L"First sentence."));
}

VSR_TEST(AiConfig, TranslationPromptNamesTargetLanguage) {
    std::string systemPrompt;
    std::string userPrompt;
    BuildTranslationPrompts(L"你好", "zh-Hans", systemPrompt, userPrompt);
    VSR_CHECK(systemPrompt.find("Simplified Chinese") != std::string::npos);
    VSR_CHECK_EQ(userPrompt, std::string("\xE4\xBD\xA0\xE5\xA5\xBD"));
    VSR_CHECK_EQ(std::string(LanguageNameForCode("ja")), std::string("Japanese"));
}

VSR_TEST(AiConfig, DashScopeNativeDetectionAndUrl) {
    VSR_CHECK(IsDashScopeEndpoint("https://dashscope.aliyuncs.com/compatible-mode/v1"));
    VSR_CHECK(IsDashScopeEndpoint("https://dashscope-intl.aliyuncs.com/compatible-mode/v1"));
    VSR_CHECK(IsDashScopeEndpoint("https://ws123.cn-beijing.maas.aliyuncs.com/compatible-mode/v1"));
    VSR_CHECK(!IsDashScopeEndpoint("https://api.openai.com/v1"));
    VSR_CHECK(!IsDashScopeEndpoint("http://127.0.0.1:8080/v1"));
    VSR_CHECK_EQ(DashScopeNativeUrl("https://dashscope.aliyuncs.com/compatible-mode/v1"),
                 std::string("https://dashscope.aliyuncs.com/api/v1/services/aigc/"
                             "multimodal-generation/generation"));
    VSR_CHECK_EQ(DashScopeNativeUrl("https://ws123.cn-beijing.maas.aliyuncs.com/compatible-mode/v1/"),
                 std::string("https://ws123.cn-beijing.maas.aliyuncs.com/api/v1/services/aigc/"
                             "multimodal-generation/generation"));
}

VSR_TEST(AiClient, DashScopeNativePayloadsAndParsing) {
    const std::string tts = BuildDashScopeTtsRequestJson("qwen3-tts-flash", L"你好");
    VSR_CHECK(tts.find("\"model\":\"qwen3-tts-flash\"") != std::string::npos);
    VSR_CHECK(tts.find("\"voice\":\"Cherry\"") != std::string::npos);
    VSR_CHECK(tts.find("\"language_type\":\"Chinese\"") != std::string::npos);
    const std::string ttsEn = BuildDashScopeTtsRequestJson("qwen3-tts-flash", L"hello");
    VSR_CHECK(ttsEn.find("\"language_type\":\"English\"") != std::string::npos);

    const std::vector<char> wav = {'R', 'I', 'F', 'F', 0, 0, 0, 0};
    const std::string asr = BuildDashScopeAsrRequestJson("qwen-audio-3.0-asr-flash", wav);
    VSR_CHECK(asr.find("\"model\":\"qwen-audio-3.0-asr-flash\"") != std::string::npos);
    VSR_CHECK(asr.find("data:audio/wav;base64,UklGRgAAAAA=") != std::string::npos);
    VSR_CHECK(asr.find("\"format\":\"wav\"") != std::string::npos);
    VSR_CHECK(asr.find("\"sample_rate\":16000") != std::string::npos);

    bool ok = false;
    const std::wstring direct = ParseDashScopeAsrText(
        R"({"output":{"text":"你好，世界"},"usage":{"characters":5}})", &ok);
    VSR_CHECK(ok);
    VSR_CHECK_EQ(direct, std::wstring(L"你好，世界"));
    const std::wstring choices = ParseDashScopeAsrText(
        R"({"output":{"choices":[{"message":{"content":[{"text":"hello"}]}}]}})", &ok);
    VSR_CHECK(ok);
    VSR_CHECK_EQ(choices, std::wstring(L"hello"));
    ParseDashScopeAsrText(R"({"code":"InvalidApiKey","message":"bad"})", &ok);
    VSR_CHECK(!ok);
}

VSR_TEST(Settings, AiDefaults) {
    Settings s;
    VSR_CHECK_EQ(s.aiProvider, std::string("openai"));
    VSR_CHECK_EQ(s.aiEndpoint, std::string("https://api.openai.com/v1"));
    VSR_CHECK(s.aiApiKey.empty());
    VSR_CHECK(s.aiSummaryModel.empty());
    VSR_CHECK(s.aiTranslationModel.empty());
    VSR_CHECK_EQ(s.aiSpeechToTextSource, std::string("local"));
    VSR_CHECK_EQ(s.aiTtsSource, std::string("local"));
    VSR_CHECK(s.aiSpeechToTextModel.empty());
    VSR_CHECK(s.aiTtsModel.empty());
}
