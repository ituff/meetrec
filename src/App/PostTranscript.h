// MeetRec - post-recording subtitle generation.
//
// The live transcript cannot be produced after the meeting because nothing
// keeps the captured PCM; the recording only has its final mixed AAC track.
// This job decodes that track to 16 kHz mono PCM with the bundled ffmpeg and
// then runs the same Silero VAD + SenseVoice pipeline off a background worker.
// It is the opt-in trade-off for users who do not want recognition CPU during
// the meeting.
//
// The saved audio is already mixed (system loopback + microphone), so cues
// cannot carry Them/Me labels; the transcript store runs without speaker
// prefixes. Recognition still happens entirely on this PC.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace vsr::app {

struct PostTranscriptRequest {
    std::filesystem::path recording;   // finalized MP4 with an audio track
    std::wstring speechModelDirectory; // empty = default model search
    std::filesystem::path outputBase;  // empty = recording path without extension
    bool chinese = true;               // UI language (no labels in this mode)
    int numThreads = 4;                // SenseVoice intra-op threads
    // Cloud speech-to-text: a non-empty speechToTextModel replaces the local
    // SenseVoice pack with the OpenAI-compatible /audio/transcriptions API.
    std::string aiEndpoint;
    std::string aiApiKey;
    std::string speechToTextModel;
    // Optional meeting summary written as <transcript base>.summary.md.
    std::string summaryModel;
    std::string summaryLanguage = "zh"; // "zh" | "en"
    // Chat model options for the summary: context window in tokens (a
    // transcript that fits is summarized in one request, otherwise it is
    // split into map-reduce chunks) and whether thinking is allowed. Thinking
    // is off by default: reasoning tokens count against the output budget and
    // can leave the visible answer empty.
    int contextWindow = 128000;
    bool allowThinking = false;
    // Live transcript path: skip decoding and only summarize <base>.txt.
    bool summaryOnly = false;
};

struct PostTranscriptResult {
    std::filesystem::path recording;
    std::filesystem::path srt;
    std::filesystem::path txt;
    std::size_t segments = 0;
    bool ok = false;
    bool cancelled = false;
    // The decode and recognition ran, but the recording contained no speech
    // the VAD accepted (silent meeting). Not an error, just nothing to write.
    bool noSpeech = false;
    std::int64_t elapsedMs = 0;
    // Meeting summary produced next to the transcript, when a summary model is
    // configured. A summary failure never invalidates the subtitles.
    bool summaryOnly = false;
    std::filesystem::path summary;
    std::wstring summaryError;
    // Technical detail for logs/toasts. Never contains recognized text.
    std::wstring error;
};

// Synchronous one-shot shared by the service and the dev CLI. `progress`
// receives 0..1 as decoded audio is fed to the recognizer and must be cheap.
PostTranscriptResult TranscribeRecording(
    const PostTranscriptRequest& request, const std::atomic<bool>* cancel = nullptr,
    const std::atomic<bool>* suspend = nullptr,
    const std::function<void(double)>& progress = {});

// True when the SenseVoice model pack can be found for `speechModelDirectory`
// (empty = default search). The UI uses it to decide whether post-recording
// subtitles can actually run before promising them on the result card.
bool PostTranscriptModelReady(const std::wstring& speechModelDirectory);

// One background worker + FIFO queue. The UI polls TakeCompleted() instead of
// receiving callbacks, so a worker never touches a window handle. Jobs are
// suspended between chunks while a new recording is active: the meeting always
// wins over post-processing.
class PostTranscriptService {
public:
    PostTranscriptService();
    ~PostTranscriptService();

    PostTranscriptService(const PostTranscriptService&) = delete;
    PostTranscriptService& operator=(const PostTranscriptService&) = delete;

    // Queues a finalized recording. Duplicate queued/active paths are ignored.
    // Returns false when the request was empty, the file is missing, or the
    // path is already queued/running.
    bool Enqueue(const PostTranscriptRequest& request);

    void Suspend(bool suspended) noexcept;

    // Drops a queued job for `recording`; cancels it when it is the active one.
    // Used when a file leaves the compressor's list before it was transcribed.
    void Remove(const std::filesystem::path& recording);

    // Cancels the active job and drops queued ones (application exit).
    void Cancel();

    struct Status {
        bool running = false;
        bool suspended = false;
        double progress = 0.0;
        std::size_t queued = 0;
        std::filesystem::path recording;
    };
    Status GetStatus() const;

    // Results finished since the previous call (UI thread).
    std::vector<PostTranscriptResult> TakeCompleted();

    // Mirrors the recording coordinator's core-based thread heuristic.
    static int DefaultThreadCount() noexcept;

private:
    struct Impl;
    static void RunWorker(std::shared_ptr<Impl> impl);

    std::shared_ptr<Impl> impl_;
    std::thread worker_;
};

} // namespace vsr::app
