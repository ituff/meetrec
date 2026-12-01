# Installer (internal MVP)

`MeetRecSetup.iss` is an [Inno Setup 6](https://jrsoftware.org/isinfo.php) project
producing **one Setup executable** for the desktop application. It is app-only: window capture
needs no display driver and no WDK (the legacy virtual display driver was removed in 1.7.0).

## Building the installer

1. Build the Release payload:
   ```powershell
   powershell -File scripts\build.ps1 -Configuration Release
   ```
2. Compile:
   ```powershell
   iscc /DConfiguration=Release installer\MeetRecSetup.iss
   ```
   Output: `installer\Output\MeetRecSetup.exe`

## What it does

| Step | Detail |
|---|---|
| Preflight | Windows 10 2004+ / Windows 11 x64; recorder not running (upgrade safety) |
| Elevation | Requires admin (Program Files, FR-002) |
| Files | `MeetRec.exe` and the optional transcription runtime DLLs → `{pf}\MeetRec` |
| Shortcuts | Start Menu group |
| Post-install | Optional app launch (skipped in silent mode) |
| Uninstall | Stops/removes files; **preserves** `%LOCALAPPDATA%\VirtualScreenRecorder` (settings, logs, recordings — AC-010) |

## Silent deployment (FR-007)

```text
MeetRecSetup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
MeetRecSetup.exe /UNINSTALL /SILENT      (via the uninstall entry point)
```

Exit codes follow Inno Setup conventions.
