#include "SpeechSelfTest.h"

#include <Infrastructure/Log.h>
#include <Infrastructure/Paths.h>
#include <Infrastructure/Strings.h>
#include <Speech/SpeechModelPack.h>
#include <Speech/SpeechSession.h>

#include "BingTranslator.h"
#include "CaptionTranslator.h"
#include "ModelDownloader.h"
#include "PostTranscript.h"

#include <Application/AiClient.h>
#include <Application/AiConfig.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <cstdio>
#include <filesystem>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace vsr::app {

namespace {

bool ReadPcm16Wav(const std::filesystem::path& path, std::uint32_t& sampleRate,
                  std::vector<std::int16_t>& mono, std::wstring& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in.good()) {
        error = L"Could not open " + path.wstring();
        return false;
    }

    char riff[12] = {};
    in.read(riff, sizeof(riff));
    if (in.gcount() != static_cast<std::streamsize>(sizeof(riff)) ||
        std::string(riff, 4) != "RIFF" || std::string(riff + 8, 4) != "WAVE") {
        error = L"Not a RIFF/WAVE file: " + path.wstring();
        return false;
    }

    std::uint16_t format = 0;
    std::uint16_t channels = 0;
    std::uint16_t bitsPerSample = 0;
    bool haveFormat = false;

    while (in.good()) {
        char id[4] = {};
        std::uint32_t size = 0;
        in.read(id, sizeof(id));
        in.read(reinterpret_cast<char*>(&size), sizeof(size));
        if (in.gcount() != static_cast<std::streamsize>(sizeof(size))) break;

        if (std::string(id, 4) == "fmt ") {
            if (size < 16) {
                error = L"Malformed WAV fmt chunk.";
                return false;
            }
            std::vector<char> fmt(size);
            in.read(fmt.data(), static_cast<std::streamsize>(size));
            std::memcpy(&format, fmt.data(), sizeof(format));
            std::memcpy(&channels, fmt.data() + 2, sizeof(channels));
            std::memcpy(&sampleRate, fmt.data() + 4, sizeof(sampleRate));
            std::memcpy(&bitsPerSample, fmt.data() + 14, sizeof(bitsPerSample));
            haveFormat = true;
        } else if (std::string(id, 4) == "data") {
            if (!haveFormat || format != 1 || bitsPerSample != 16 || channels == 0 ||
                sampleRate == 0) {
                error = L"Only 16-bit PCM WAV is supported (format=" +
                        std::to_wstring(format) + L", bits=" +
                        std::to_wstring(bitsPerSample) + L").";
                return false;
            }
            std::vector<std::int16_t> interleaved(size / sizeof(std::int16_t));
            in.read(reinterpret_cast<char*>(interleaved.data()),
                    static_cast<std::streamsize>(interleaved.size() *
                                                 sizeof(std::int16_t)));
            const std::size_t frames = interleaved.size() / channels;
            mono.resize(frames);
            for (std::size_t frame = 0; frame < frames; ++frame) {
                std::int32_t sum = 0;
                for (std::uint16_t channel = 0; channel < channels; ++channel) {
                    sum += interleaved[frame * channels + channel];
                }
                mono[frame] = static_cast<std::int16_t>(
                    sum / static_cast<std::int32_t>(channels));
            }
            return true;
        } else {
            in.seekg(size, std::ios::cur);
        }
        if (size % 2 != 0) in.seekg(1, std::ios::cur); // RIFF word alignment
    }
    error = L"No WAV data chunk found.";
    return false;
}

} // namespace

int RunSpeechModelDownload() {
    LogConfig logConfig;
    logConfig.directory = LogDir();
    Logger::Instance().Configure(logConfig);

    const speech::SpeechModelStatus existing = speech::LocateSpeechModel();
    if (existing.ready) {
        wprintf(L"[speech-model] already installed: %s\n",
                existing.paths.directory.c_str());
        return 0;
    }

    std::atomic<bool> cancel{false};
    int lastPercent = -1;
    const ModelInstallResult result = DownloadAndInstallSpeechModel(
        cancel, [&lastPercent](const ModelInstallProgress& progress) {
            if (progress.percent == lastPercent) return;
            lastPercent = progress.percent;
            wprintf(L"\r[speech-model] %d%%", progress.percent);
            fflush(stdout);
        });
    wprintf(L"\n");
    if (!result.ok) {
        wprintf(L"[speech-model] FAILED: %s\n", result.error.c_str());
        return 1;
    }
    wprintf(L"[speech-model] installed to %s\n", result.directory.c_str());
    return 0;
}

int RunTranslationTest(int argc, wchar_t* argv[]) {
    if (argc < 3) {
        wprintf(L"usage: MeetRec --translate-test \"<text>\" [--to en]\n");
        return 2;
    }
    const std::wstring text = argv[2];
    std::string target = "en";
    for (int i = 3; i + 1 < argc; i += 2) {
        if (wcscmp(argv[i], L"--to") == 0) target = WideToUtf8(argv[i + 1]);
    }
    const TranslationResult result = TranslateWithBing(text, target);
    if (!result.ok) {
        wprintf(L"[translate] FAILED: %s\n", result.error.c_str());
        return 1;
    }
    wprintf(L"[translate] %hs <- %hs: %s\n", target.c_str(),
            result.detectedLanguage.c_str(), result.text.c_str());
    return 0;
}

int RunCaptionTranslateTest(int argc, wchar_t* argv[]) {
    if (argc < 3) {
        wprintf(L"usage: MeetRec --caption-translate-test \"<text>\" [--to en]\n");
        return 2;
    }
    const std::wstring text = argv[2];
    std::string target = "en";
    for (int i = 3; i + 1 < argc; i += 2) {
        if (wcscmp(argv[i], L"--to") == 0) target = WideToUtf8(argv[i + 1]);
    }

    auto feed = std::make_shared<speech::CaptionFeed>();
    feed->Push(text, false, 0, 1'000'000);
    CaptionTranslator translator(feed);
    translator.SetTargetLanguage(target);

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (std::chrono::steady_clock::now() < deadline) {
        translator.Poll(true);
        const auto cues = feed->Snapshot(1);
        if (!cues.empty() && !cues[0].translation.empty()) {
            wprintf(L"[caption-translate] %hs: %s\n", target.c_str(),
                    cues[0].translation.c_str());
            translator.Stop();
            return 0;
        }
        if (!cues.empty() && cues[0].translationFailed) break;
        Sleep(200);
    }
    translator.Stop();
    wprintf(L"[caption-translate] FAILED\n");
    return 1;
}

int RunTranscribeRecordingTest(int argc, wchar_t* argv[]) {
    LogConfig logConfig;
    logConfig.directory = LogDir();
    Logger::Instance().Configure(logConfig);

    if (argc < 3) {
        wprintf(L"usage: MeetRec --transcribe-recording <mp4> [--model <dir>] "
                L"[--out <base>] [--lang zh|en] [--service] [--endpoint <url>] "
                L"[--key <api-key>] [--stt-model <model>] [--summary-model <model>] "
                L"[--summary-lang zh|en] [--summary-only]\n");
        return 2;
    }

    PostTranscriptRequest request;
    request.recording = argv[2];
    bool chinese = true;
    bool useService = false;
    for (int i = 3; i < argc;) {
        if (wcscmp(argv[i], L"--service") == 0) {
            useService = true;
            ++i;
            continue;
        }
        if (wcscmp(argv[i], L"--summary-only") == 0) {
            request.summaryOnly = true;
            ++i;
            continue;
        }
        if (i + 1 >= argc) break;
        if (wcscmp(argv[i], L"--model") == 0) {
            request.speechModelDirectory = argv[i + 1];
        } else if (wcscmp(argv[i], L"--out") == 0) {
            request.outputBase = argv[i + 1];
        } else if (wcscmp(argv[i], L"--lang") == 0) {
            chinese = wcscmp(argv[i + 1], L"en") != 0;
        } else if (wcscmp(argv[i], L"--endpoint") == 0) {
            request.aiEndpoint = WideToUtf8(argv[i + 1]);
        } else if (wcscmp(argv[i], L"--key") == 0) {
            request.aiApiKey = WideToUtf8(argv[i + 1]);
        } else if (wcscmp(argv[i], L"--stt-model") == 0) {
            request.speechToTextModel = WideToUtf8(argv[i + 1]);
        } else if (wcscmp(argv[i], L"--summary-model") == 0) {
            request.summaryModel = WideToUtf8(argv[i + 1]);
        } else if (wcscmp(argv[i], L"--summary-lang") == 0) {
            request.summaryLanguage = WideToUtf8(argv[i + 1]);
        }
        i += 2;
    }
    request.chinese = chinese;
    request.numThreads = PostTranscriptService::DefaultThreadCount();

    const std::filesystem::path outputBase =
        request.outputBase.empty()
            ? request.recording.parent_path() / request.recording.stem()
            : request.outputBase;
    wprintf(L"[transcribe] %s -> %s\n", request.recording.c_str(), outputBase.c_str());

    PostTranscriptResult result;
    if (useService) {
        // Exercises the GUI path: queue + background worker + polled result.
        PostTranscriptService service;
        if (!service.Enqueue(request)) {
            wprintf(L"[transcribe] FAILED: the service rejected the job\n");
            return 1;
        }
        int lastBucket = -1;
        for (;;) {
            const std::vector<PostTranscriptResult> completed = service.TakeCompleted();
            if (!completed.empty()) {
                result = completed.front();
                break;
            }
            const int percent =
                static_cast<int>(service.GetStatus().progress * 100.0);
            const int bucket = percent / 10;
            if (bucket != lastBucket) {
                lastBucket = bucket;
                wprintf(L"\r[transcribe] service %3d%%", percent);
                fflush(stdout);
            }
            Sleep(200);
        }
    } else {
        int lastBucket = -1;
        result = TranscribeRecording(
            request, nullptr, nullptr, [&lastBucket](double progress) {
                const int percent = static_cast<int>(progress * 100.0);
                const int bucket = percent / 10;
                if (bucket == lastBucket) return;
                lastBucket = bucket;
                wprintf(L"\r[transcribe] feeding %3d%%", percent);
                fflush(stdout);
            });
    }
    wprintf(L"\n");
    if (result.cancelled) {
        wprintf(L"[transcribe] cancelled\n");
        return 1;
    }
    if (!result.ok) {
        wprintf(L"[transcribe] FAILED: %s\n", result.error.c_str());
        return 1;
    }
    wprintf(L"[transcribe] segments=%zu elapsed=%lld ms\n", result.segments,
            static_cast<long long>(result.elapsedMs));
    wprintf(L"[transcribe] srt: %s\n", result.srt.c_str());
    wprintf(L"[transcribe] txt: %s\n", result.txt.c_str());
    if (!result.summary.empty()) {
        wprintf(L"[transcribe] summary: %s\n", result.summary.c_str());
    }
    if (!result.summaryError.empty()) {
        wprintf(L"[transcribe] summary failed: %s\n", result.summaryError.c_str());
    }
    return 0;
}

int RunAiSelfTest(int argc, wchar_t* argv[]) {
    if (argc < 3) {
        wprintf(L"usage: MeetRec --ai-models-test <endpoint> [--key <api-key>]\n"
                L"       MeetRec --ai-chat-test <endpoint> --model <model> [--key <api-key>] "
                L"[--prompt <text>]\n");
        return 2;
    }
    const std::wstring mode = argv[1];
    ai::EndpointConfig config;
    config.endpoint = WideToUtf8(argv[2]);
    std::string model;
    std::wstring prompt;
    for (int i = 3; i + 1 < argc; i += 2) {
        if (wcscmp(argv[i], L"--key") == 0) config.apiKey = WideToUtf8(argv[i + 1]);
        else if (wcscmp(argv[i], L"--model") == 0) model = WideToUtf8(argv[i + 1]);
        else if (wcscmp(argv[i], L"--prompt") == 0) prompt = argv[i + 1];
    }
    if (mode == L"--ai-models-test") {
        const ai::ModelListResult result = ai::ListModels(config);
        if (!result.ok) {
            wprintf(L"[ai-models] FAILED: %s\n", result.error.c_str());
            return 1;
        }
        wprintf(L"[ai-models] %zu models\n", result.models.size());
        for (size_t i = 0; i < result.models.size() && i < 12; ++i) {
            wprintf(L"  %hs\n", result.models[i].c_str());
        }
        return 0;
    }
    if (mode == L"--ai-chat-test") {
        if (model.empty()) {
            wprintf(L"[ai-chat] --model is required\n");
            return 2;
        }
        const std::wstring text = prompt.empty() ? L"Reply with OK." : prompt;
        const ai::ChatResult result = ai::ChatCompletion(
            config, model, "You are a helpful assistant.", WideToUtf8(text), 0.1, 128, 60000);
        if (!result.ok) {
            wprintf(L"[ai-chat] FAILED: %s\n", result.error.c_str());
            return 1;
        }
        wprintf(L"[ai-chat] %s\n", result.text.c_str());
        return 0;
    }
    wprintf(L"[ai] unknown mode\n");
    return 2;
}

int RunSpeechSelfTest(int argc, wchar_t* argv[]) {    LogConfig logConfig;
    logConfig.directory = LogDir();
    Logger::Instance().Configure(logConfig);

    if (argc < 3) {
        wprintf(L"usage: MeetRec --speech-test <wav> [--model <dir>] [--out <base>]\n");
        return 2;
    }

    const std::filesystem::path wav = argv[2];
    std::filesystem::path modelOverride;
    std::filesystem::path outputBase;
    for (int i = 3; i + 1 < argc; i += 2) {
        if (wcscmp(argv[i], L"--model") == 0) modelOverride = argv[i + 1];
        else if (wcscmp(argv[i], L"--out") == 0) outputBase = argv[i + 1];
    }
    if (outputBase.empty()) {
        outputBase = wav.parent_path() / (wav.stem().wstring() + L".meetrec-speech");
    }

    const speech::SpeechModelStatus model = speech::LocateSpeechModel(modelOverride);
    if (!model.ready) {
        wprintf(L"[speech-test] model pack not ready: %s\n  dir: %s\n",
                model.detail.c_str(), model.paths.directory.c_str());
        return 1;
    }

    std::uint32_t sampleRate = 0;
    std::vector<std::int16_t> mono;
    std::wstring error;
    if (!ReadPcm16Wav(wav, sampleRate, mono, error)) {
        wprintf(L"[speech-test] %s\n", error.c_str());
        return 1;
    }
    const double seconds = static_cast<double>(mono.size()) / sampleRate;
    wprintf(L"[speech-test] %zu frames, %u Hz, %.1f s\n", mono.size(), sampleRate,
            seconds);

    speech::SpeechSessionOptions options;
    options.model = model.paths;
    options.basePath = outputBase;
    options.sourceSampleRate = sampleRate;
    options.microphone = false;
    options.chinese = true;
    options.numThreads = 4;

    auto session = speech::SpeechSession::Start(options);
    if (!session) {
        const Error e = session.TakeError();
        wprintf(L"[speech-test] session start failed: %s\n", e.technicalMessage.c_str());
        return 1;
    }
    if (!session.Value()->WaitForReady(30'000)) {
        const auto status = session.Value()->GetStatus();
        wprintf(L"[speech-test] model load failed: %s\n", status.detail.c_str());
        return 1;
    }

    const std::size_t chunkFrames = std::max<std::size_t>(1, sampleRate / 5);
    std::size_t offset = 0;
    std::int64_t timestampUs = 0;
    while (offset < mono.size()) {
        const std::size_t frames = std::min(chunkFrames, mono.size() - offset);
        session.Value()->PushAudio(false, mono.data() + offset, frames, timestampUs);
        offset += frames;
        timestampUs += static_cast<std::int64_t>(frames) * 1'000'000 /
                       static_cast<std::int64_t>(sampleRate);
    }

    session.Value()->Stop();
    const speech::TranscriptStore::Written written = session.Value()->Finalize();
    const auto status = session.Value()->GetStatus();
    wprintf(L"[speech-test] state=%d segments=%zu\n", static_cast<int>(status.state),
            status.segments);
    wprintf(L"[speech-test] srt: %s\n", written.srt.c_str());
    wprintf(L"[speech-test] txt: %s\n", written.txt.c_str());
    return written.srt.empty() ? 1 : 0;
}

} // namespace vsr::app
