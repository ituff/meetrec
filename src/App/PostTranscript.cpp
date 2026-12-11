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
#include <deque>
#include <fstream>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>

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

// Deletes the decoded PCM regardless of how the job ends. The file can be
// large (32 KB per second of audio); leaving it next to the recording would
// surprise the user after a crash-free run.
struct TempPcmFile {
    std::filesystem::path path;
    ~TempPcmFile() {
        if (path.empty()) return;
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }
};

std::int64_t ElapsedMs(std::chrono::steady_clock::time_point started) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now() - started)
        .count();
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

    const speech::SpeechModelStatus model =
        speech::LocateSpeechModel(std::filesystem::path(request.speechModelDirectory));
    if (!model.ready) {
        return fail(L"The speech model is not installed. " + model.detail);
    }

    auto ffmpeg = transcode::LocateFfmpeg();
    if (!ffmpeg) {
        return fail(L"ffmpeg is required to read the recording audio: " +
                    ffmpeg.TakeError().technicalMessage);
    }

    const std::filesystem::path base = BasePathFor(request);
    const std::filesystem::path pcmPath =
        request.recording.parent_path() /
        (request.recording.stem().wstring() + L".meetrec-asr.tmp.pcm");
    TempPcmFile pcmGuard{pcmPath};

    log::Info("Speech", "POST_TRANSCRIPT_STARTED", L"",
              L"Generating subtitles from the finalized recording.",
              {{"recording", WideToUtf8(request.recording.wstring())},
               {"model", WideToUtf8(model.paths.model.wstring())},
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
    result.elapsedMs = ElapsedMs(started);
    log::Info("Speech", "POST_TRANSCRIPT_FINALIZED", L"",
              L"Post-recording subtitles were written next to the recording.",
              {{"recording", WideToUtf8(request.recording.wstring())},
               {"srt", WideToUtf8(result.srt.wstring())},
               {"txt", WideToUtf8(result.txt.wstring())},
               {"segments", std::to_string(result.segments)},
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
