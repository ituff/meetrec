#include "LocalTts.h"

#include <windows.h>
#include <objbase.h>
#include <sapi.h>

#include <Infrastructure/Strings.h>

#pragma comment(lib, "sapi.lib")
#pragma comment(lib, "ole32.lib")

namespace vsr::ai {

namespace {

struct ComInit {
    HRESULT hr = E_FAIL;
    ComInit() { hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); }
    ~ComInit() {
        if (hr == S_OK || hr == S_FALSE) CoUninitialize();
    }
    bool ok() const { return hr == S_OK || hr == S_FALSE || hr == RPC_E_CHANGED_MODE; }
};

} // namespace

bool LocalTtsAvailable() {
    ComInit com;
    if (!com.ok()) return false;
    ISpVoice* voice = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice,
                                  reinterpret_cast<void**>(&voice));
    const bool engineOk = SUCCEEDED(hr) && voice != nullptr;
    if (voice != nullptr) voice->Release();
    if (!engineOk) return false;

    ISpObjectTokenCategory* category = nullptr;
    hr = CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL,
                          IID_ISpObjectTokenCategory,
                          reinterpret_cast<void**>(&category));
    if (SUCCEEDED(hr) && category != nullptr) {
        bool hasVoices = false;
        if (SUCCEEDED(category->SetId(SPCAT_VOICES, FALSE))) {
            IEnumSpObjectTokens* tokens = nullptr;
            if (SUCCEEDED(category->EnumTokens(nullptr, nullptr, &tokens)) &&
                tokens != nullptr) {
                ULONG count = 0;
                if (SUCCEEDED(tokens->GetCount(&count))) hasVoices = count > 0;
                tokens->Release();
            }
        }
        category->Release();
        return hasVoices;
    }
    // Could not inspect the voice category; the engine itself instantiated.
    return true;
}

bool SpeakLocalTts(const std::wstring& text, std::wstring* error) {
    if (text.empty()) {
        if (error != nullptr) *error = L"No text to speak.";
        return false;
    }
    ComInit com;
    if (!com.ok()) {
        if (error != nullptr) *error = L"COM could not be initialized.";
        return false;
    }
    ISpVoice* voice = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice,
                                  reinterpret_cast<void**>(&voice));
    if (FAILED(hr) || voice == nullptr) {
        if (error != nullptr) {
            *error = L"Windows SAPI voice is unavailable (" + FormatHresult(hr) + L").";
        }
        return false;
    }
    hr = voice->Speak(text.c_str(), SPF_DEFAULT, nullptr);
    voice->Release();
    if (FAILED(hr)) {
        if (error != nullptr) {
            *error = L"Windows SAPI failed to speak (" + FormatHresult(hr) + L").";
        }
        return false;
    }
    return true;
}

} // namespace vsr::ai
