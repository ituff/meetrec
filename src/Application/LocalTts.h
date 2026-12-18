// MeetRec - local text-to-speech through Windows SAPI (SpVoice).
//
// The "local" TTS option uses the voices that ship with Windows, so no model
// download is needed. Both helpers are synchronous and may block; call them
// from a worker thread.
#pragma once

#include <string>

namespace vsr::ai {

// True when the SAPI voice engine can be created and at least one voice token
// is installed.
bool LocalTtsAvailable();

// Speaks `text` with the default SAPI voice. Returns false and fills `error`
// when the engine or voice is unavailable.
bool SpeakLocalTts(const std::wstring& text, std::wstring* error = nullptr);

} // namespace vsr::ai
