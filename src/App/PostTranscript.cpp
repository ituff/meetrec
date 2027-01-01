#include "PostTranscript.h"

#include <Infrastructure/Log.h>
#include <Infrastructure/Strings.h>
#include <Speech/SpeechModelPack.h>
#include <Speech/SpeechSession.h>
#include <Transcode/Arguments.h>
#include <Transcode/ChildProcess.h>
#include <Transcode/Probe.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <fstream>
#include <iterator>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>

#include <Application/AiClient.h>
#include <Application/AiConfig.h>

namespace vsr::app {

namespace {

constexpr int kDecodeSampleRate = 16000;
constexpr std::size_t kChunkFrames = kDecodeSampleRate / 5; // 200 ms
constexpr DWORD kDecodeTimeoutMs = 30 * 60 * 1000;

std::filesystem::path BasePathFor(const PostTranscriptRequest& request) {
    if (!request.outputBase.empty()) return request.outputBase;
    return request.recording.parent_path() / request.recording.stem();
}

std::wstring Shorten(std::wstring text, std::size_t maxChars) {
    if (text.size() <= maxChars) return text;
    text.resize(maxChars);
    text += L"...";
    return text;
}

// Deletes the decoded PCM regardless of how the job ends. The file is large
// (32 KB per second of audio) and lives in the per-user temp directory, not
// next to the recording: the recordings folder is often synced to OneDrive,
// and a leftover there would be uploaded and surprise the user. A failed
// delete is logged instead of silently ignored.
struct TempPcmFile {
    std::filesystem::path path;
    ~TempPcmFile() {
        if (path.empty()) return;
        std::error_code ec;
        std::filesystem::remove(path, ec);
        if (ec) {
            log::Warning("Speech", "POST_TRANSCRIPT_TEMP_LEFTOVER", L"",
                         L"The temporary decoded audio could not be deleted.",
                         {{"path", WideToUtf8(path.wstring())},
                          {"detail", ec.message()}});
        }
    }
};

// Stable per recording path under %TEMP%\MeetRec, so a leftover from a
// crashed run is replaced by the next job instead of accumulating.
std::filesystem::path TempPcmPathFor(const std::filesystem::path& recording) {
    std::error_code ec;
    std::filesystem::path dir = std::filesystem::temp_directory_path(ec);
    if (ec || dir.empty()) {
        dir = recording.parent_path();
    } else {
        dir /= L"MeetRec";
        std::filesystem::create_directories(dir, ec);
    }
    std::uint64_t hash = 1469598103934665603ull;
    for (const wchar_t ch : recording.wstring()) {
        hash ^= static_cast<std::uint64_t>(ch);
        hash *= 1099511628211ull;
    }
    wchar_t name[48] = {};
    std::swprintf(name, sizeof(name) / sizeof(name[0]), L"asr-%016llX.pcm",
                  static_cast<unsigned long long>(hash));
    return dir / name;
}

std::int64_t ElapsedMs(std::chrono::steady_clock::time_point started) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now() - started)
        .count();
}

constexpr std::uint32_t kCloudSampleRate = 16000;
// DashScope's qwen-audio-asr-flash caps a single request at 5 minutes, so a
// 4-minute chunk keeps every provider under its per-file / per-request limit
// (OpenAI's 25 MB cap is ~13 minutes at 16 kHz mono s16le).
constexpr std::size_t kCloudChunkSeconds = 240;
// Audio kept after the last speech-like second when trimming the silent tail,
// so the final word is never clipped.
constexpr std::uint64_t kCloudTailPadSeconds = 3;
// A chunk that fails to transcribe and is quieter than this (about -44 dBFS)
// is treated as "no speech in this chunk" instead of a hard failure.
constexpr double kCloudQuietChunkRms = 200.0;
// Output budgets for the summary calls. The old 900-token chunk budget was
// sized for non-reasoning models; 2048/4096 leave room for long bullet lists
// and for a thinking model's reasoning when the user enables it.
constexpr int kSummaryPartMaxTokens = 2048;
constexpr int kSummaryFinalMaxTokens = 4096;

bool PathExists(const std::filesystem::path& path) {
    std::error_code ec;
    return std::filesystem::exists(path, ec) && !ec;
}

std::string ReadUtf8TextFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.good()) return {};
    std::string text((std::istreambuf_iterator<char>(in)),
                     std::istreambuf_iterator<char>());
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);
    }
    return text;
}

std::filesystem::path ChooseSummaryPath(const std::filesystem::path& base) {
    for (int attempt = 0; attempt < 1000; ++attempt) {
        const std::filesystem::path candidate =
            attempt == 0
                ? std::filesystem::path(base.wstring() + L".summary.md")
                : std::filesystem::path(base.wstring() + L"-" +
                                        std::to_wstring(attempt) + L".summary.md");
        if (!PathExists(candidate)) return candidate;
    }
    return std::filesystem::path(base.wstring() + L".summary.md");
}

bool WriteSummaryFile(const std::filesystem::path& path, const std::string& utf8) {
    const std::filesystem::path temp = path.wstring() + L".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out.good()) return false;
        out.write("\xEF\xBB\xBF", 3);
        out.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
        out.flush();
        if (!out.good()) {
            out.close();
            std::error_code ec;
            std::filesystem::remove(temp, ec);
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temp, path, ec);
    if (ec) {
        std::error_code removeEc;
        std::filesystem::remove(temp, removeEc);
        return false;
    }
    return true;
}

std::filesystem::path GenerateMeetingSummary(const PostTranscriptRequest& request,
                                             const std::filesystem::path& txtPath,
                                             std::wstring& error) {
    const std::string transcript = ReadUtf8TextFile(txtPath);
    if (transcript.empty()) {
        error = L"The transcript is empty; no summary was written.";
        return {};
    }
    ai::EndpointConfig config;
    config.endpoint = request.aiEndpoint;
    config.apiKey = request.aiApiKey;
    const std::string language = request.summaryLanguage == "en" ? "en" : "zh";
    const int contextTokens = ai::NormalizeContextWindow(request.contextWindow);
    const std::size_t inputBudget =
        ai::SummaryInputBudgetTokens(contextTokens, kSummaryFinalMaxTokens);
    std::vector<std::string> chunks;
    if (ai::EstimateTokensUtf8(transcript) <= inputBudget) {
        chunks.push_back(transcript);
    } else {
        chunks = ai::SplitTranscriptByTokens(transcript, inputBudget);
    }
    log::Info("Speech", "MEETING_SUMMARY_STARTED", L"",
              L"Generating a meeting summary from the transcript.",
              {{"recording", WideToUtf8(request.recording.wstring())},
               {"model", request.summaryModel},
               {"chunks", std::to_string(chunks.size())},
               {"contextTokens", std::to_string(contextTokens)},
               {"thinking", request.allowThinking ? "1" : "0"}});
    std::wstring summaryText;
    if (chunks.size() <= 1) {
        std::string systemPrompt;
        std::string userPrompt;
        ai::BuildSummaryFinalPrompts(transcript, language, systemPrompt, userPrompt);
        const ai::ChatResult chat = ai::ChatCompletion(
            config, request.summaryModel, systemPrompt, userPrompt, 0.2,
            kSummaryFinalMaxTokens, 180000, request.allowThinking);
        if (!chat.ok) {
            error = chat.error;
            return {};
        }
        summaryText = chat.text;
    } else {
        std::string notes;
        for (std::size_t i = 0; i < chunks.size(); ++i) {
            std::string systemPrompt;
            std::string userPrompt;
            ai::BuildSummaryPartPrompts(chunks[i], language, static_cast<int>(i + 1),
                                        static_cast<int>(chunks.size()), systemPrompt,
                                        userPrompt);
            const ai::ChatResult chat = ai::ChatCompletion(
                config, request.summaryModel, systemPrompt, userPrompt, 0.2,
                kSummaryPartMaxTokens, 120000, request.allowThinking);
            if (!chat.ok) {
                error = chat.error;
                return {};
            }
            if (!notes.empty()) notes += "\n\n";
            notes += WideToUtf8(chat.text);
        }
        std::string systemPrompt;
        std::string userPrompt;
        ai::BuildSummaryFinalPrompts(notes, language, systemPrompt, userPrompt);
        const ai::ChatResult chat = ai::ChatCompletion(
            config, request.summaryModel, systemPrompt, userPrompt, 0.2,
            kSummaryFinalMaxTokens, 180000, request.allowThinking);
        if (!chat.ok) {
            error = chat.error;
            return {};
        }
        summaryText = chat.text;
    }
    if (summaryText.empty()) {
        error = L"The summary response was empty.";
        return {};
    }
    if (summaryText.back() != L'\n') summaryText.push_back(L'\n');
    const std::filesystem::path base = txtPath.parent_path() / txtPath.stem();
    const std::filesystem::path outPath = ChooseSummaryPath(base);
    if (!WriteSummaryFile(outPath, WideToUtf8(summaryText))) {
        error = L"Could not write " + outPath.wstring();
        return {};
    }
    log::Info("Speech", "MEETING_SUMMARY_WRITTEN", L"",
              L"A meeting summary was written next to the transcript.",
              {{"summary", WideToUtf8(outPath.wstring())},
               {"model", request.summaryModel}});
    return outPath;
}

// Walks backwards in one-second windows and returns the end frame (exclusive)
// of the last window that looks like speech, or 0 when none does. `allSilent`
// is true only when every scanned window is digital silence, so a very quiet
// but real recording is not mistaken for an empty one.
std::uint64_t CloudSpeechEndFrame(const std::filesystem::path& pcmPath,
                                  std::uint64_t totalFrames, bool& allSilent) {
    constexpr std::uint64_t kWindowFrames = kCloudSampleRate; // one second
    allSilent = true;
    std::ifstream pcm(pcmPath, std::ios::binary);
    if (!pcm.good()) {
        allSilent = false;
        return 0;
    }
    std::vector<char> window(static_cast<std::size_t>(kWindowFrames) * sizeof(std::int16_t));
    std::uint64_t end = totalFrames;
    while (end > 0) {
        const std::uint64_t start = end > kWindowFrames ? end - kWindowFrames : 0;
        const std::size_t frames = static_cast<std::size_t>(end - start);
        pcm.seekg(static_cast<std::streamoff>(start * sizeof(std::int16_t)), std::ios::beg);
        if (!pcm.good()) {
            allSilent = false;
            return 0;
        }
        pcm.read(window.data(), static_cast<std::streamsize>(frames * sizeof(std::int16_t)));
        const std::size_t got = static_cast<std::size_t>(pcm.gcount()) / sizeof(std::int16_t);
        if (got == 0) {
            allSilent = false;
            return 0;
        }
        const std::size_t bytes = got * sizeof(std::int16_t);
        if (!ai::IsSilentPcm16(window.data(), bytes)) allSilent = false;
        if (ai::IsSpeechWindowPcm16(window.data(), bytes)) return end;
        end = start;
    }
    return 0;
}

// Decodes nothing: the caller already produced 16 kHz mono s16le PCM. The
// silent tail is trimmed at the last speech-like second and the rest is
// sliced into 4-minute chunks, each uploaded as a WAV so long meetings stay
// under the provider's per-request limit. Chunks that are digital silence are
// skipped without an upload: DashScope rejects speechless audio with HTTP 400
// and an empty JSON body, and an all-silent meeting should end up as noSpeech
// rather than as a hard error. Returns false on hard failure or cancel; the
// caller inspects result.cancelled / result.error.
bool TranscribeCloudPcm(const PostTranscriptRequest& request,
                        const std::filesystem::path& pcmPath,
                        const std::filesystem::path& base,
                        const std::atomic<bool>* cancel, const std::atomic<bool>* suspend,
                        const std::function<void(double)>& progress,
                        PostTranscriptResult& result) {
    std::error_code sizeError;
    const std::uintmax_t pcmBytes = std::filesystem::file_size(pcmPath, sizeError);
    if (sizeError || pcmBytes < sizeof(std::int16_t)) {
        result.error = L"The recording has no audio samples.";
        return false;
    }
    const std::uint64_t totalFrames = pcmBytes / sizeof(std::int16_t);
    bool allSilent = false;
    const std::uint64_t speechEnd = CloudSpeechEndFrame(pcmPath, totalFrames, allSilent);
    if (speechEnd == 0 && allSilent) {
        // Nothing but digital silence: no upload, and an empty result.srt
        // makes TranscribeRecording report noSpeech.
        return true;
    }
    std::uint64_t usableFrames = totalFrames;
    if (speechEnd > 0) {
        const std::uint64_t pad =
            static_cast<std::uint64_t>(kCloudSampleRate) * kCloudTailPadSeconds;
        usableFrames = std::min<std::uint64_t>(totalFrames, speechEnd + pad);
    }
    const std::size_t chunkFrames =
        static_cast<std::size_t>(kCloudSampleRate) * kCloudChunkSeconds;
    const std::size_t chunkCount = static_cast<std::size_t>(
        (usableFrames + chunkFrames - 1) / chunkFrames);
    std::ifstream pcm(pcmPath, std::ios::binary);
    if (!pcm.good()) {
        result.error = L"Could not read the decoded audio: " + pcmPath.wstring();
        return false;
    }
    ai::EndpointConfig config;
    config.endpoint = request.aiEndpoint;
    config.apiKey = request.aiApiKey;
    const std::string language = request.chinese ? "zh" : "en";
    speech::TranscriptStore store(request.chinese, false);
    std::vector<std::int16_t> buffer(chunkFrames);
    std::uint64_t framesRead = 0;
    for (std::size_t chunk = 0; chunk < chunkCount; ++chunk) {
        while (suspend != nullptr && suspend->load() &&
               !(cancel != nullptr && cancel->load())) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        if (cancel != nullptr && cancel->load()) {
            result.cancelled = true;
            return false;
        }
        const std::size_t want = static_cast<std::size_t>(
            std::min<std::uint64_t>(chunkFrames, usableFrames - framesRead));
        pcm.read(reinterpret_cast<char*>(buffer.data()),
                 static_cast<std::streamsize>(want * sizeof(std::int16_t)));
        const std::size_t gotFrames =
            pcm.gcount() > 0
                ? static_cast<std::size_t>(pcm.gcount()) / sizeof(std::int16_t)
                : 0;
        if (gotFrames == 0) break;
        const std::size_t gotBytes = gotFrames * sizeof(std::int16_t);
        const char* chunkData = reinterpret_cast<const char*>(buffer.data());
        const ai::Pcm16Level level = ai::MeasurePcm16(chunkData, gotBytes);
        const auto advance = [&]() {
            framesRead += gotFrames;
            if (progress) {
                progress(static_cast<double>(framesRead) /
                         static_cast<double>(usableFrames));
            }
        };
        if (ai::IsSilentPcm16(chunkData, gotBytes)) {
            log::Info("Speech", "POST_TRANSCRIPT_CHUNK_SKIPPED", L"",
                      L"A silent audio chunk was not sent to the cloud recognizer.",
                      {{"chunk", std::to_string(chunk + 1)},
                       {"chunks", std::to_string(chunkCount)},
                       {"reason", "silence"}});
            advance();
            continue;
        }
        const std::vector<char> wav = ai::BuildWavFromPcm16Mono(
            chunkData, gotBytes, kCloudSampleRate);
        if (wav.empty()) {
            result.error = L"Could not build the audio chunk for cloud transcription.";
            return false;
        }
        const ai::TranscriptionResult cloud = ai::TranscribeAudio(
            config, request.speechToTextModel, wav, "audio.wav", language);
        if (!cloud.ok) {
            // DashScope answers HTTP 400 with an empty JSON body when the
            // audio holds no speech at all. A near-silent chunk is treated as
            // empty instead of failing the whole recording.
            if ((cloud.status == 400 || cloud.status == 422) &&
                level.rms < kCloudQuietChunkRms) {
                log::Info("Speech", "POST_TRANSCRIPT_CHUNK_SKIPPED", L"",
                          L"A speechless audio chunk was skipped after the recognizer rejected it.",
                          {{"chunk", std::to_string(chunk + 1)},
                           {"chunks", std::to_string(chunkCount)},
                           {"reason", "rejected"},
                           {"status", std::to_string(cloud.status)}});
                advance();
                continue;
            }
            result.error = L"Cloud transcription failed (chunk " +
                           std::to_wstring(chunk + 1) + L"/" +
                           std::to_wstring(chunkCount) + L"): " + cloud.error;
            return false;
        }
        const double chunkStart =
            static_cast<double>(framesRead) / static_cast<double>(kCloudSampleRate);
        const double chunkDuration =
            static_cast<double>(gotFrames) / static_cast<double>(kCloudSampleRate);
        if (!cloud.segments.empty()) {
            for (const ai::TranscriptionSegment& segment : cloud.segments) {
                const double start = chunkStart + std::max(0.0, segment.startSeconds);
                double end = chunkStart + std::max(segment.startSeconds, segment.endSeconds);
                if (end <= start) {
                    end = std::min(chunkStart + chunkDuration, start + 1.0);
                }
                if (end <= start) end = start + 0.5;
                speech::TranscriptSegment transcriptSegment;
                transcriptSegment.startUs =
                    static_cast<std::int64_t>(start * 1'000'000.0);
                transcriptSegment.endUs = static_cast<std::int64_t>(end * 1'000'000.0);
                transcriptSegment.text = segment.text;
                store.Add(std::move(transcriptSegment));
            }
        } else if (!cloud.text.empty()) {
            const std::vector<std::wstring> cues =
                ai::SplitPlainTextIntoCues(cloud.text, request.chinese);
            if (!cues.empty()) {
                std::size_t totalChars = 0;
                for (const std::wstring& cue : cues) totalChars += cue.size();
                if (totalChars == 0) totalChars = 1;
                double cursor = chunkStart;
                for (const std::wstring& cue : cues) {
                    const double share = static_cast<double>(cue.size()) /
                                         static_cast<double>(totalChars);
                    const double duration = chunkDuration * share;
                    speech::TranscriptSegment transcriptSegment;
                    transcriptSegment.startUs =
                        static_cast<std::int64_t>(cursor * 1'000'000.0);
                    transcriptSegment.endUs =
                        static_cast<std::int64_t>((cursor + duration) * 1'000'000.0);
                    transcriptSegment.text = cue;
                    store.Add(std::move(transcriptSegment));
                    cursor += duration;
                }
            }
        }
        advance();
    }
    if (framesRead == 0) {
        result.error = L"The recording has no audio samples.";
        return false;
    }
    const speech::TranscriptStore::Written written = store.Finalize(base);
    result.segments = store.Count();
    result.srt = written.srt;
    result.txt = written.txt;
    return true;
}

} // namespace

PostTranscriptResult TranscribeRecording(
    const PostTranscriptRequest& request, const std::atomic<bool>* cancel,
    const std::atomic<bool>* suspend,
    const std::function<void(double)>& progress) {
    PostTranscriptResult result;
    result.recording = request.recording;
    const auto started = std::chrono::steady_clock::now();

    const auto fail = [&](std::wstring error) {
        result.ok = false;
        result.error = std::move(error);
        result.elapsedMs = ElapsedMs(started);
        log::Warning("Speech", "POST_TRANSCRIPT_FAILED", L"",
                     L"Post-recording subtitles could not be generated.",
                     {{"recording", WideToUtf8(request.recording.wstring())},
                      {"detail", WideToUtf8(Shorten(result.error, 400))},
                      {"elapsedMs", std::to_string(result.elapsedMs)}});
        return result;
    };

    const auto cancelled = [&]() {
        result.cancelled = true;
        result.elapsedMs = ElapsedMs(started);
        log::Info("Speech", "POST_TRANSCRIPT_CANCELLED", L"",
                  L"Post-recording subtitle generation was cancelled.",
                  {{"recording", WideToUtf8(request.recording.wstring())},
                   {"elapsedMs", std::to_string(result.elapsedMs)}});
        return result;
    };

    std::error_code fsError;
    if (request.recording.empty() ||
        !std::filesystem::is_regular_file(request.recording, fsError)) {
        return fail(L"The recording file is missing: " + request.recording.wstring());
    }
    if (cancel != nullptr && cancel->load()) return cancelled();

    const bool cloudSpeech = !request.speechToTextModel.empty();
    if (request.summaryOnly) {
        const std::filesystem::path base = BasePathFor(request);
        const std::filesystem::path txtPath =
            std::filesystem::path(base.wstring() + L".txt");
        if (!std::filesystem::is_regular_file(txtPath, fsError)) {
            return fail(L"The transcript file is missing: " + txtPath.wstring());
        }
        if (request.summaryModel.empty()) {
            return fail(L"No summary model is configured.");
        }
        std::wstring summaryError;
        const std::filesystem::path summary =
            GenerateMeetingSummary(request, txtPath, summaryError);
        if (summary.empty()) {
            return fail(summaryError.empty() ? L"Meeting summary generation failed."
                                             : summaryError);
        }
        result.summaryOnly = true;
        result.summary = summary;
        result.ok = true;
        result.elapsedMs = ElapsedMs(started);
        log::Info("Speech", "MEETING_SUMMARY_FINALIZED", L"",
                  L"A meeting summary was generated from the live transcript.",
                  {{"recording", WideToUtf8(request.recording.wstring())},
                   {"summary", WideToUtf8(summary.wstring())},
                   {"elapsedMs", std::to_string(result.elapsedMs)}});
        return result;
    }

    speech::SpeechModelStatus model;
    if (!cloudSpeech) {
        model = speech::LocateSpeechModel(std::filesystem::path(request.speechModelDirectory));
        if (!model.ready) {
            return fail(L"The speech model is not installed. " + model.detail);
        }
    }

    auto ffmpeg = transcode::LocateFfmpeg();
    if (!ffmpeg) {
        return fail(L"ffmpeg is required to read the recording audio: " +
                    ffmpeg.TakeError().technicalMessage);
    }

    const std::filesystem::path base = BasePathFor(request);
    const std::filesystem::path pcmPath = TempPcmPathFor(request.recording);
    TempPcmFile pcmGuard{pcmPath};
    {
        // Replace a leftover from a crashed run before ffmpeg writes again.
        std::error_code staleEc;
        std::filesystem::remove(pcmPath, staleEc);
    }

    log::Info("Speech", "POST_TRANSCRIPT_STARTED", L"",
              L"Generating subtitles from the finalized recording.",
              {{"recording", WideToUtf8(request.recording.wstring())},
               {"model", cloudSpeech ? request.speechToTextModel
                                     : WideToUtf8(model.paths.model.wstring())},
               {"threads", std::to_string(request.numThreads)}});

    transcode::StreamOptions options;
    options.cancel = cancel;
    options.timeoutMs = kDecodeTimeoutMs;
    options.stdoutLimitBytes = 0;
    std::string stderrTail;
    bool timedOut = false;
    auto decoded = transcode::RunChildStream(
        ffmpeg.Value(),
        transcode::BuildPcmExtractArguments(request.recording.wstring(),
                                            pcmPath.wstring()),
        options, stderrTail, timedOut);
    if (!decoded) {
        return fail(L"The recording audio could not be decoded: " +
                    decoded.TakeError().technicalMessage);
    }
    if (cancel != nullptr && cancel->load()) return cancelled();
    if (timedOut) {
        return fail(L"Decoding the recording audio timed out.");
    }
    if (decoded.Value() != 0) {
        std::wstring detail = stderrTail.empty()
                                  ? std::wstring(L"ffmpeg exited with code ") +
                                        std::to_wstring(decoded.Value())
                                  : Shorten(Utf8ToWide(stderrTail), 400);
        return fail(L"The recording has no readable audio track. " + detail);
    }

    if (cloudSpeech) {
        if (!TranscribeCloudPcm(request, pcmPath, base, cancel, suspend, progress,
                                result)) {
            if (result.cancelled) return cancelled();
            return fail(result.error.empty() ? L"Cloud transcription failed."
                                             : result.error);
        }
    } else {
        std::error_code sizeError;
        const std::uintmax_t pcmBytes = std::filesystem::file_size(pcmPath, sizeError);
        if (sizeError || pcmBytes < sizeof(std::int16_t)) {
            return fail(L"The recording has no audio samples.");
        }
        const std::uint64_t totalFrames = pcmBytes / sizeof(std::int16_t);

        std::ifstream pcm(pcmPath, std::ios::binary);
        if (!pcm.good()) {
            return fail(L"Could not read the decoded audio: " + pcmPath.wstring());
        }

        speech::SpeechSessionOptions speechOptions;
        speechOptions.model = model.paths;
        speechOptions.basePath = base;
        speechOptions.sourceSampleRate = kDecodeSampleRate;
        speechOptions.microphone = false;
        speechOptions.chinese = request.chinese;
        speechOptions.speakerLabels = false; // mixed track: no source separation
        speechOptions.numThreads = std::max(1, request.numThreads);
        // Keep ~3 s of decoded audio queued: enough to keep the recognizer busy,
        // small enough that a suspend (new recording) drains almost immediately.
        speechOptions.maxQueuedInputs = 16;

        auto session = speech::SpeechSession::Start(speechOptions);
        if (!session) {
            return fail(L"The speech session could not start: " +
                        session.TakeError().technicalMessage);
        }
        if (!session.Value()->WaitForReady(30'000)) {
            const speech::SpeechSession::Status status = session.Value()->GetStatus();
            session.Value()->Discard();
            return fail(status.detail.empty() ? L"The speech model could not be loaded."
                                              : L"The speech model could not be loaded: " +
                                                    status.detail);
        }

        std::vector<std::int16_t> buffer(kChunkFrames);
        std::uint64_t framesRead = 0;
        bool aborted = false;
        while (framesRead < totalFrames) {
            if (cancel != nullptr && cancel->load()) {
                aborted = true;
                break;
            }
            while (suspend != nullptr && suspend->load() &&
                   !(cancel != nullptr && cancel->load())) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            if (cancel != nullptr && cancel->load()) {
                aborted = true;
                break;
            }

            const std::size_t want = static_cast<std::size_t>(
                std::min<std::uint64_t>(kChunkFrames, totalFrames - framesRead));
            pcm.read(reinterpret_cast<char*>(buffer.data()),
                     static_cast<std::streamsize>(want * sizeof(std::int16_t)));
            const std::size_t gotFrames =
                pcm.gcount() > 0
                    ? static_cast<std::size_t>(pcm.gcount()) / sizeof(std::int16_t)
                    : 0;
            if (gotFrames == 0) break;

            const std::int64_t timestampUs =
                static_cast<std::int64_t>(framesRead) * 1'000'000 / kDecodeSampleRate;
            if (!session.Value()->PushAudioBlocking(false, buffer.data(), gotFrames,
                                                    timestampUs, cancel)) {
                aborted = true;
                break;
            }
            framesRead += gotFrames;
            if (progress) {
                progress(static_cast<double>(framesRead) /
                         static_cast<double>(totalFrames));
            }
        }

        if (aborted) {
            session.Value()->Stop();
            session.Value()->Discard();
            return cancelled();
        }

        // Flushes the in-flight VAD utterance and waits for the last decodes.
        session.Value()->Stop();
        result.segments = session.Value()->GetStatus().segments;
        const speech::TranscriptStore::Written written = session.Value()->Finalize();
        result.srt = written.srt;
        result.txt = written.txt;
    }

    if (result.srt.empty()) {
        result.ok = false;
        result.noSpeech = true;
        result.error = L"No speech was recognized; no subtitle file was written.";
        result.elapsedMs = ElapsedMs(started);
        log::Info("Speech", "POST_TRANSCRIPT_NO_SPEECH", L"",
                  L"Post-recording subtitles produced no cues.",
                  {{"recording", WideToUtf8(request.recording.wstring())},
                   {"elapsedMs", std::to_string(result.elapsedMs)}});
        return result;
    }

    result.ok = true;
    if (!request.summaryModel.empty()) {
        std::wstring summaryError;
        const std::filesystem::path summary =
            GenerateMeetingSummary(request, result.txt, summaryError);
        if (!summary.empty()) {
            result.summary = summary;
        } else {
            result.summaryError = summaryError.empty()
                                      ? L"Meeting summary generation failed."
                                      : summaryError;
            log::Warning("Speech", "MEETING_SUMMARY_FAILED", L"",
                         L"Subtitles were written, but the meeting summary failed.",
                         {{"recording", WideToUtf8(request.recording.wstring())},
                          {"detail", WideToUtf8(Shorten(result.summaryError, 400))}});
        }
    }
    result.elapsedMs = ElapsedMs(started);
    log::Info("Speech", "POST_TRANSCRIPT_FINALIZED", L"",
              L"Post-recording subtitles were written next to the recording.",
              {{"recording", WideToUtf8(request.recording.wstring())},
               {"srt", WideToUtf8(result.srt.wstring())},
               {"txt", WideToUtf8(result.txt.wstring())},
               {"segments", std::to_string(result.segments)},
               {"summary", result.summary.empty() ? std::string()
                                                  : WideToUtf8(result.summary.wstring())},
               {"elapsedMs", std::to_string(result.elapsedMs)}});
    return result;
}

struct PostTranscriptService::Impl {
    mutable std::mutex mutex;
    std::condition_variable cv;
    std::deque<PostTranscriptRequest> queue;
    std::vector<PostTranscriptResult> completed;
    std::filesystem::path activeRecording; // guarded by mutex

    std::atomic<bool> stopping{false};
    std::atomic<bool> suspended{false};
    std::atomic<bool> jobCancel{false};
    std::atomic<bool> running{false};
    std::atomic<double> progress{0.0};

    std::mutex doneMutex;
    std::condition_variable doneCv;
    std::atomic<bool> done{false};
};

bool PostTranscriptModelReady(const std::wstring& speechModelDirectory) {
    const speech::SpeechModelStatus status = speech::LocateSpeechModel(
        std::filesystem::path(speechModelDirectory));
    return status.ready;
}

PostTranscriptService::PostTranscriptService() : impl_(std::make_shared<Impl>()) {
    worker_ = std::thread([impl = impl_] { RunWorker(impl); });
}

PostTranscriptService::~PostTranscriptService() {
    if (impl_ != nullptr) {
        impl_->stopping.store(true, std::memory_order_release);
        impl_->jobCancel.store(true, std::memory_order_release);
        impl_->cv.notify_all();
        std::unique_lock<std::mutex> lock(impl_->doneMutex);
        const bool finished = impl_->doneCv.wait_for(
            lock, std::chrono::seconds(5), [this] { return impl_->done.load(); });
        lock.unlock();
        if (!finished) {
            // The worker is inside a model load or decode that outlived the
            // bounded teardown. It owns a shared reference to Impl, so
            // detaching cannot touch freed memory; the process is exiting.
            if (worker_.joinable()) worker_.detach();
            return;
        }
    }
    if (worker_.joinable()) worker_.join();
}

bool PostTranscriptService::Enqueue(const PostTranscriptRequest& request) {
    if (impl_ == nullptr || request.recording.empty()) return false;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(request.recording, ec)) {
        log::Warning("Speech", "POST_TRANSCRIPT_FILE_MISSING", L"",
                     L"A post-recording subtitle job was skipped because the file "
                     L"is missing.",
                     {{"recording", WideToUtf8(request.recording.wstring())}});
        return false;
    }

    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->activeRecording == request.recording) return false;
    for (const PostTranscriptRequest& queued : impl_->queue) {
        if (queued.recording == request.recording) return false;
    }
    impl_->queue.push_back(request);
    impl_->cv.notify_one();
    return true;
}

void PostTranscriptService::Suspend(bool suspended) noexcept {
    if (impl_ != nullptr) impl_->suspended.store(suspended, std::memory_order_relaxed);
}

void PostTranscriptService::Remove(const std::filesystem::path& recording) {
    if (impl_ == nullptr || recording.empty()) return;
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->queue.erase(
        std::remove_if(impl_->queue.begin(), impl_->queue.end(),
                       [&recording](const PostTranscriptRequest& request) {
                           return request.recording == recording;
                       }),
        impl_->queue.end());
    if (impl_->activeRecording == recording) {
        impl_->jobCancel.store(true, std::memory_order_release);
    }
}

void PostTranscriptService::Cancel() {
    if (impl_ == nullptr) return;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->queue.clear();
    }
    impl_->jobCancel.store(true, std::memory_order_release);
}

PostTranscriptService::Status PostTranscriptService::GetStatus() const {
    Status status;
    if (impl_ == nullptr) return status;
    std::lock_guard<std::mutex> lock(impl_->mutex);
    status.running = impl_->running.load(std::memory_order_relaxed);
    status.suspended = impl_->suspended.load(std::memory_order_relaxed);
    status.progress = impl_->progress.load(std::memory_order_relaxed);
    status.queued = impl_->queue.size();
    status.recording = impl_->activeRecording;
    return status;
}

std::vector<PostTranscriptResult> PostTranscriptService::TakeCompleted() {
    std::vector<PostTranscriptResult> results;
    if (impl_ == nullptr) return results;
    std::lock_guard<std::mutex> lock(impl_->mutex);
    results.swap(impl_->completed);
    return results;
}

int PostTranscriptService::DefaultThreadCount() noexcept {
    const unsigned cores = std::thread::hardware_concurrency();
    return static_cast<int>(cores >= 8 ? 4u : (cores >= 4 ? 2u : 1u));
}

void PostTranscriptService::RunWorker(std::shared_ptr<Impl> impl) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        PostTranscriptRequest request;
        {
            std::unique_lock<std::mutex> lock(impl->mutex);
            impl->cv.wait(lock, [&impl] {
                return impl->stopping.load(std::memory_order_acquire) ||
                       !impl->queue.empty();
            });
            if (impl->stopping.load(std::memory_order_acquire)) break;
            if (impl->queue.empty()) continue;
            request = std::move(impl->queue.front());
            impl->queue.pop_front();
            impl->activeRecording = request.recording;
        }

        impl->jobCancel.store(false, std::memory_order_release);
        impl->progress.store(0.0, std::memory_order_relaxed);
        impl->running.store(true, std::memory_order_release);
        PostTranscriptResult result = TranscribeRecording(
            request, &impl->jobCancel, &impl->suspended, [&impl](double value) {
                impl->progress.store(value, std::memory_order_relaxed);
            });
        impl->running.store(false, std::memory_order_release);

        {
            std::lock_guard<std::mutex> lock(impl->mutex);
            impl->activeRecording.clear();
            // A cancel during application shutdown is not a user-visible
            // result; everything else (success, no speech, failure) is.
            if (!result.cancelled) impl->completed.push_back(std::move(result));
        }
    }

    {
        std::lock_guard<std::mutex> lock(impl->doneMutex);
        impl->done.store(true, std::memory_order_release);
    }
    impl->doneCv.notify_all();
}

} // namespace vsr::app
