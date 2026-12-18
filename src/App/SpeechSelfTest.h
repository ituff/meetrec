// MeetRec - `--speech-test` development/QA entry point (P1).
//
// Runs the real SpeechSession (Silero VAD + SenseVoice int8) over a 16-bit
// PCM WAV without capture or encoding, then writes the same .srt/.txt pair a
// recording would produce. Used to validate the model pack and timestamp
// mapping on real meeting audio.
#pragma once

namespace vsr::app {

// argv: --speech-test <wav> [--model <dir>] [--out <base>]
int RunSpeechSelfTest(int argc, wchar_t* argv[]);

// Full post-recording path: decode an existing MP4's audio with ffmpeg and
// write <base>.srt/.txt through the same VAD + SenseVoice session.
// argv: --transcribe-recording <mp4> [--model <dir>] [--out <base>] [--lang zh|en]
//       [--service]  (queue through PostTranscriptService instead of the one-shot)
int RunTranscribeRecordingTest(int argc, wchar_t* argv[]);

// Downloads and installs the pinned speech model with console progress.
// Used by support/QA and by `--download-speech-model`.
int RunSpeechModelDownload();

// argv: --translate-test "<text>" [--to <lang>]
int RunTranslationTest(int argc, wchar_t* argv[]);

// End-to-end CaptionFeed -> CaptionTranslator -> Bing -> feed test.
// argv: --caption-translate-test "<text>" [--to <lang>]
int RunCaptionTranslateTest(int argc, wchar_t* argv[]);

// AI connectivity test against an OpenAI-compatible endpoint.
// argv: --ai-models-test <endpoint> [--key <api-key>]
//       --ai-chat-test <endpoint> --model <model> [--key <api-key>] [--prompt <text>]
int RunAiSelfTest(int argc, wchar_t* argv[]);

} // namespace vsr::app
