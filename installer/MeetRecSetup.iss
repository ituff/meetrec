; ============================================================================
;  Virtual Screen Recorder - internal MVP installer (T090; ADR-006)
;  Inno Setup 6.x. Build:
;    iscc /DConfiguration=Release installer\MeetRecSetup.iss
;
;  Silent switches (FR-007): /SILENT /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
;  App-only: window capture needs no display driver and no WDK.
; ============================================================================

#define AppName "MeetRec"
#define AppVersion "1.7.0.0"
#define AppPublisher "Allen Cheng"
#define AppExe "MeetRec.exe"
#ifndef Configuration
#define Configuration "Release"
#endif

[Setup]
AppId={{6B1E5D2A-93C7-4A6E-9C04-2F8D51A7B301}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
AppCopyright=Copyright (C) 2026 Allen Cheng
; MeetRec is free software under the GNU GPL v3; setup shows the license page.
LicenseFile=..\LICENSE
DefaultDirName={autopf}\MeetRec
DefaultGroupName=MeetRec
DisableProgramGroupPage=yes
OutputDir=Output
OutputBaseFilename=MeetRecSetup
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
; Elevation is required for Program Files (FR-002).
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayIcon={app}\{#AppExe}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
; Application (FR-003: runs unelevated; manifest requests asInvoker).
Source: "..\artifacts\{#Configuration}\app\MeetRec.exe"; DestDir: "{app}"; Flags: ignoreversion
; GPL-3.0 license text shipped with the installation.
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
; Optional local-transcription runtime (delay-loaded; recording works without it).
Source: "..\artifacts\{#Configuration}\app\sherpa-onnx-c-api.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\artifacts\{#Configuration}\app\onnxruntime.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\artifacts\{#Configuration}\app\onnxruntime_providers_shared.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"

[Run]
Filename: "{app}\{#AppExe}"; Description: "Launch {#AppName}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; Recordings and settings under {localappdata} are intentionally preserved
; (AC-010): nothing under %LOCALAPPDATA%\VirtualScreenRecorder is deleted here.

[Code]
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  BuildStr: String;
  Build: Integer;
begin
  Result := '';
  // Preflight: Windows 10 2004+ / Windows 11 x64 (FR-001, NFR-030).
  if (not RegQueryStringValue(HKLM, 'SOFTWARE\Microsoft\Windows NT\CurrentVersion',
       'CurrentBuildNumber', BuildStr))
     or (not TryStrToInt(BuildStr, Build))
     or (Build < 19041) then
  begin
    Result := 'MeetRec requires Windows 10 version 2004 (x64) or later.';
    Exit;
  end;

  // Stop a running recorder before replacing files (upgrade handling).
  if FindWindowByClassName('VsrMainWindow') <> 0 then
  begin
    MsgBox('MeetRec is running. Close it (and stop any recording) before installing.',
      mbError, MB_OK);
    Result := 'MeetRec is running. Close it before installing.';
  end;
end;
