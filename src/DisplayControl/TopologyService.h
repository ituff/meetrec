// Virtual Screen Recorder - display topology service.
//
// Enumerates the active display paths through the Display Configuration APIs
// for the diagnostics/self-check summary. Recording itself is window-based and
// never depends on display topology. No fixed display ordinals are used.
#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include <Infrastructure/Error.h>

namespace vsr::display {

struct MonitorDescriptor {
    std::wstring stableId;        // identity-derived stable key
    std::wstring friendlyName;    // monitor EDID name
    std::wstring gdiDeviceName;   // e.g. \\.\DISPLAY3 (diagnostics only)
    HMONITOR handle = nullptr;
    RECT monitorRect{};           // desktop coordinates
    RECT workRect{};              // work area excluding taskbar
    UINT dpiX = 96;
    UINT dpiY = 96;
    bool primary = false;
};

class TopologyService {
public:
    // Enumerates every active monitor in the current desktop.
    static std::vector<MonitorDescriptor> EnumerateMonitors(Error* error = nullptr);

    // Diagnostics helper: sanitized topology snapshot (no user content).
    struct TopologySummary {
        struct Entry {
            std::wstring friendlyName;
            std::wstring gdiDeviceName;
            long x = 0, y = 0, w = 0, h = 0;
            UINT dpiX = 96;
            bool primary = false;
        };
        std::vector<Entry> monitors;
    };
    static TopologySummary Summarize();
};

} // namespace vsr::display
