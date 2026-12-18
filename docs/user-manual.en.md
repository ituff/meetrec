# MeetRec User Manual

> Applies to: MeetRec 1.8.2 · Windows 10 2004+ x64 / Windows 11 x64
> A step-by-step, illustrated guide to everyday use; this manual will also be published to the
> GitHub Wiki once the repository goes public.

## Contents

1. [What is MeetRec?](#1-what-is-meetrec)
2. [Download and install](#2-download-and-install)
3. [The main window at a glance](#3-the-main-window-at-a-glance)
4. [Step by step: record a meeting](#4-step-by-step-record-a-meeting)
5. [Recording from the tray](#5-recording-from-the-tray)
6. [Compressing older recordings](#6-compressing-older-recordings)
7. [Settings reference](#7-settings-reference)
8. [Troubleshooting](#8-troubleshooting)
9. [Known limitations](#9-known-limitations)
10. [FAQ](#10-faq)

---

## 1. What is MeetRec?

MeetRec is a **window recorder for meetings and demos**: it records **one** application window
of your choice (a Teams/Zoom/Tencent Meeting call, a slide deck being presented, …), optionally
mixes in system audio (the other participants) and your microphone, and saves a clean
**H.264 MP4**.

- Other windows, notifications and popups **never appear** in the recording — ideal for private
  online meetings and demos.
- Portable, no installer, no admin rights, no driver needed.
- UI available in Simplified Chinese and English.

![Workflow](images/workflow.svg)

## 2. Download and install

### 2.1 System requirements

| Item | Requirement |
|---|---|
| OS | Windows 10 2004 (build 19041) or newer **x64**, or Windows 11 x64 |
| CPU | Intel / AMD x64 processor |
| GPU | Direct3D 11 capable GPU with a current vendor driver |
| Rights | **No** administrator rights |
| Dependencies | **No** VC++ runtime (statically linked), **no** separate ffmpeg install (bundled) |

> **There is no 32-bit build.** 32-bit Windows and ARM64 are out of scope.

### 2.2 Download

1. Open the project's [Releases page](https://github.com/ituff/meetrec/releases/latest).
2. Download `MeetRec-<version>-win64-with-ffmpeg.zip` (≈100 MB, ffmpeg included).

### 2.3 Install (extract) and first run

1. Extract the **whole** archive into a writable directory, e.g. `D:\Apps\MeetRec`.
   > ⚠️ Keep the folder intact: `ffmpeg.exe` and its DLLs must stay next to `MeetRec.exe`,
   > or the bundled ffmpeg recording backend cannot be used.
2. Double-click `MeetRec.exe`.
3. On first launch Windows SmartScreen may warn about an unknown publisher (the binary is not
   code-signed yet): click **More info → Run anyway**.
4. MeetRec opens its main window and creates a tray icon (the camera icon near the clock).

### 2.4 Where MeetRec keeps its data

| Content | Location |
|---|---|
| Settings | `%LOCALAPPDATA%\VirtualScreenRecorder\settings.json` |
| Logs | `%LOCALAPPDATA%\VirtualScreenRecorder\Logs\` |
| Diagnostics | `%LOCALAPPDATA%\VirtualScreenRecorder\Diagnostics\` |
| Default output | Your *Videos* folder (changeable in Settings → Recording) |

> Upgrading or moving the app does not lose your configuration — the data folder name is fixed.

## 3. The main window at a glance

![Main window and all states](images/ui-overview.png)

*UI illustration from 1.5; 1.6 adds the footer CC caption button and merges the title-bar entries into the **⋯** menu.*

> Note: the composite above is from 1.5.1 and earlier. **Since 1.5.2** the title bar's top
> right is the **Compress videos** button plus a single **⋯ More** menu — the standalone
> ⚙ Settings button is gone, and Settings is the first item of that menu:

![Title-bar entries and the More menu since 1.5.2](images/ui-more-menu.png)

| Area | Purpose |
|---|---|
| ① Target window | The selected window card; *Change…* re-opens the picker |
| ② Audio | Independent toggles, device selectors and **live level meters** for system audio (participants) and microphone (your voice) |
| ③ Other settings | Quality (default Standard 1080p / 30 FPS) and save location |
| Preview | Live 10 FPS preview of the target — what you see is what gets recorded; disable with *Show preview* |
| Footer | Status capsule (Ready / Recording / Paused / Finished / Error) + the primary action button |
| Top-right entries | **Compress videos** opens the compressor; the **⋯** menu: Settings... / Check for updates... / Help... / Exit |

The remaining states — recording (timer + Pause / Stop & save), paused, the result card, the
error card, the settings window, the tray menu and the recording toast — are shown in the
image above and explained step by step below.

## 4. Step by step: record a meeting

### Step 1: Pick the window

1. Start MeetRec and make sure the meeting/demo window is **open and not minimized**.
2. Click *Select window* to open the picker:
   - Type a keyword of the window title in the search box (e.g. "Weekly sync");
   - or tick **Meeting apps only** to list just meeting software (Teams, Zoom, Tencent
     Meeting, Feishu/Lark, DingTalk, …, Google Meet in a browser);
   - each row shows the app icon and window title — click your target.
3. Back on the main window the target card shows your choice and the preview appears.

> 💡 The recording captures the **whole window** (title bar included). Do not minimize the
> target while recording — Windows may stop redrawing a minimized app and the video freezes
> (the UI shows this hint).

### Step 2: Verify audio (wear headphones)

As soon as a window is selected the level meters go live — **verify before you record**:

1. **System audio (participants)**: toggle on and pick the speaker/headset device (default is
   fine). Ask a participant to say something and watch the green meter.
2. **Microphone (your voice)**: toggle on and pick your microphone; speak and watch the meter.
3. The two sources are **independent**: either alone works, both off records video-only.
4. **Wear headphones**: without them the microphone also picks up your speakers and the
   recording contains an echo of the participants.
5. **Pick the devices the meeting app itself uses**: Teams / Zoom / Tencent Meeting keep their
   own audio device selection which may differ from the Windows default — match them in the two
   selectors, otherwise that source ends up **silent**.

![Audio mixing](images/audio-mix.svg)

### Step 3: Quality and save location

- **Quality**: the default *Standard (1080p, 30 FPS)* is the recommended choice for meeting
  recordings; 60 FPS buys nothing for slides or talking heads and produces larger files.
  Switch presets only for high-motion demos.
- **Aspect ratio**: the output frame is always the preset 16:9 size. If the recorded window is
  any other shape (4:3, portrait, ultrawide), the picture is fitted at its own aspect ratio and
  centred with black bars (letterbox/pillarbox) — it is never stretched.
- **Save location**: defaults to a *Screen recordings* folder inside your *Videos* directory;
  click *Browse…* to change it.
- Each recording gets its own folder, e.g. `Screen recordings\Recording_yyyyMMdd_HHmmss\`.
  The video (`Recording_yyyyMMdd_HHmmss.mp4`), subtitles (`.srt`/`.txt`), meeting summary
  (`.summary.md`) and the compressed `-min.mp4` all live in that folder instead of being
  scattered in the save location. Name collisions get a numeric suffix and never overwrite
  older recordings.

### Step 4: Start recording

1. Confirm the footer shows **Ready**.
2. Click the blue **Start recording** button. The status moves to *Preparing…*, then
   *Recording*; the buttons become *Pause* and the red *Stop & save*, and the timer starts.
3. While recording, the audio setup controls are temporarily disabled (to avoid accidental
   changes), but the level meters keep moving so you can watch both sources.

> 🎙 Mute during a recording: the microphone button left of **Pause**, the tray item
> *Mute recording mic*, or the global **Ctrl+Alt+M** shortcut mutes the microphone in the
> **recording only** — the meeting app still hears you. Press it again to restore. Muting the
> microphone in Windows Sound settings / Volume Mixer is detected automatically and removes it
> from the recording. A meeting app's own Mute button is internal to that app and cannot be
> read by MeetRec, so use the button or shortcut when you want the recording to be silent.

### Step 5 (optional): Pause / resume

- Click **Pause**: nothing is recorded while paused and the timer stops; status shows *Paused*.
- Click **Resume recording** to continue.

### Step 6: Stop and save

Click the red **Stop & save** button. The status briefly shows *Saving…* (muxing the MP4),
then the **result card** appears.

### Step 7: Use the result card

The result card shows file name, duration, size and path, with three actions:

- **Open file** — play the finished MP4 in your default player;
- **Open folder** — locate it in File Explorer;
- **Record again** — return to Ready with the same settings for the next session.

### Step 8 (optional): Save a meeting transcript

1. Enable **Settings → Captions → Save a meeting transcript while recording**. At least one audio source
   (system audio or microphone) must be enabled. The first time, MeetRec asks whether to
   download the speech model (~155 MB); choosing Yes shows download/verify/extract progress
   with a Cancel button. The model is installed into `models\sensevoice\` next to the app
   (or `%LOCALAPPDATA%\VirtualScreenRecorder\models\sensevoice` when the app folder is not
   writable). For offline use, put the model files in `models\sensevoice\` manually or point
   `VSR_SPEECH_MODEL_DIR` at an existing model directory. When the model is missing, a
   **Download** button also appears next to
   the transcript option.

   | First-run prompt | Download progress |
   |---|---|
   | ![Download prompt](images/ui-model-prompt.png) | ![Download progress](images/ui-model-download.png) |

2. Once the model is ready the status shows “Model ready” and the checkbox stays on.
3. Record normally. After stop, `<recording>.srt` (subtitles) and `<recording>.txt` (plain
   transcript) are written next to the MP4, labelled "Them" (system audio) and "Me"
   (microphone).

**Prefer no recognition during the meeting?** That is what the default does:
**Settings → Captions → Generate subtitles after recording** is **on by default**. MeetRec records
without the speech worker and, once the MP4 is finalized, decodes its audio track and writes
`<recording>.srt`/`.txt` in the background. The result card shows queued/running/done with a
progress bar and asks you to keep MeetRec open; the job pauses while a new recording is active.

- The saved audio is the mixed system + microphone track, so these cues have **no "Them"/"Me"
  labels**; use the live transcript when speaker labels matter.
- With both options enabled, the live transcript keeps the job and no second pass runs.
- If the speech model is not installed, no subtitles are written and the result card says so
  rather than reporting a failure.
- **At startup**, if the option is on but the model pack is missing, MeetRec asks whether to
  download it (about 155 MB). Choosing No keeps things as they are; you can download it or turn
  the option off later in Settings → Captions.
- The choice is remembered: an explicit "off" survives upgrades and is not re-enabled by the
  new default.
- Closing MeetRec while the job runs asks for confirmation first; confirming cancels the job and
  discards its `.partial.srt` journal.

![Caption settings](images/ui-captions-settings.png)

*Settings → Captions: enable the transcript and live captions, pick the caption style, and
optionally translate captions.*

Notes:

- Recognition is local; audio is never uploaded. Supported languages: Mandarin, Cantonese,
  English, Japanese and Korean.
- SenseVoice has no hotword boosting; names and product terms may be wrong and need review.
- With **Show live captions while recording** enabled, a sentence-level caption overlay
  follows the recorded window. Toggle it with the footer **CC icon** button (hover for the
  current state and shortcut), the tray menu, or `Ctrl+Alt+S`. It is click-through, never
  appears in the MP4, and hides while paused or when the target is minimized. Cues appear per
  sentence, not word by word.

  ![Footer caption button](images/ui-caption-button.png)

  *The CC icon button left of Start recording; hover for a tooltip, click to toggle.*
- **Caption style** lets you change the font, size, text color and anchor (bottom center /
  top center / bottom left / bottom right). The **Auto** color follows the speaker: blue for
  the participants, green for you.
- **Translate live captions** adds a target language. The overlay then shows the original
  (small, dim) and the translation (larger). Translation uses the free Bing/Edge public
  endpoint: **only the recognized text is sent to Microsoft; audio is never uploaded**.
  Disable the option for fully local recognition.

  ![Live caption overlay](images/ui-caption-overlay.png)

  *Live overlay during recording: original on top in small dim text, translation below it;
  click-through and never captured into the MP4.*

- Drag the **grip** in the overlay's top-right corner to reposition it; double-click the grip to
  return to the selected anchor. The position is remembered and resets when the anchor changes.
  Everything except the grip stays click-through.
- During recording, `<recording>.partial.srt` is kept as a crash-safe journal; the final
  `.srt`/`.txt` are written after stop.
- If the model pack or runtime DLLs are missing, recording still works and only the transcript
  is skipped (see the log).

## 5. Recording from the tray

- You can minimize MeetRec itself while recording (**this minimizes MeetRec — not the recorded
  meeting window**, which must stay visible).
- Tray menu: Open / Pause-Resume / Mute-Unmute / Stop / Settings / Compress videos / Check for updates / Help / Exit.
- While recording, a **non-activating** toast shows the current target and duration; clicking
  it returns to the main window without stealing focus.

## 6. Compressing older recordings

Besides recording new meetings, MeetRec can re-encode **videos recorded earlier by other apps**
with the same screen-content recipe and write a smaller H.264 MP4. The same window can also just
generate subtitles for those videos, or do "compress + subtitles" in one pass.

### 6.1 Open the compressor

Click the **Compress videos** button in the main window header, or choose *Compress videos...*
from the tray menu. The compressor is a separate window, so you can keep preparing the next
meeting while it works.

### 6.2 Add files

- Click *Add videos...* to pick one or more files, or drag files onto the window.
- Common formats are supported: MP4, MKV, MOV, AVI, WMV, FLV, TS, WebM.
- Duration, resolution, size and codec are read automatically; if probing fails you can still
  try to compress.

### 6.3 Quality and resolution

| Quality | Best for | Notes |
|---|---|---|
| Light | Smallest files, text/slides | Lowest bitrate ceiling |
| Standard | Meeting recordings (recommended) | Capped CRF + screen-content tuning |
| High | Motion-heavy demos | Higher bitrate, more detail |

*Resolution* keeps the source size by default. Choosing 720p or 1080p downscales while keeping
the aspect ratio; files get noticeably smaller but text becomes softer.

*Hardware acceleration* is off by default. When enabled, the window detects and uses the GPU
encoder (Intel QSV / NVIDIA NVENC / AMD AMF): much faster, but files are usually somewhat
larger than CPU encoding at a similar quality. The switch is greyed out when no usable hardware
is found, and a failed hardware job automatically falls back to CPU encoding.

### 6.4 Choose a task

The *Task* dropdown decides what the batch does:

| Task | What happens | When to use it |
|---|---|---|
| Compress only (default) | Re-encode and shrink the file | You just need a smaller file |
| Subtitles only | No re-encoding; generate `.srt` / `.txt` for the original | The file is small enough, it only lacks subtitles |
| Compress + subtitles | Compress first, then transcribe the **compressed** file | Get a smaller file and subtitles in one pass |

- Speech recognition runs on this PC; videos are never uploaded. If the model is not installed,
  choosing a subtitle task tells you to install it first.
- With *Subtitles only* the quality, resolution and hardware controls are greyed out (nothing is
  re-encoded), and subtitles are written next to the video.
- With *Compress + subtitles* the subtitle pass starts **automatically** when compression finishes;
  there is no second click.
- Each row merges both phases: compressing -> subtitles queued -> subtitles xx% -> subtitles ready.

### 6.5 Output folder and estimate

- Output goes next to the source by default, named `<name>-min.mp4`.
- *Change...* selects one folder for every queued file.
- Name collisions get `-2`, `-3`, ...; **the source and existing files are never overwritten**.
- The line below the settings shows an upper bound for the output size; when the source bitrate
  is already low, MeetRec warns that gains may be limited.

### 6.6 Start processing

The bottom-right button processes the queue one file at a time. Its label follows the task:
*Start compressing*, *Start subtitles* or *Start processing*.

- Each row shows progress and speed; the footer shows the current file and an ETA.
- *Cancel current* stops the running file and puts it back in the queue; start again to resume.
- *Open file* plays the result, and double-clicking a finished row does the same. Subtitle tasks
  also offer *Open folder*.
- **Compression and transcription both pause automatically while MeetRec is recording** and resume
  afterwards, so they never compete with the recorder for CPU.

### 6.7 Notes

- Compression is lossy re-encoding; already-small files may not shrink much.
- Failures show a reason and never modify the source.
- `ffprobe.exe` must sit next to `MeetRec.exe` (the release package includes it).

## 7. Settings reference

Open *⋯ More → Settings...* from the main window header. Five pages:

| Page | Options |
|---|---|
| **General** | UI language (system / 简体中文 / English), theme (system / light / dark), automatic update checks, tray behavior |
| **Audio** | Level meter and default device related options |
| **Recording** | Save location, file name format, encoder (Automatic / Hardware GPU / Software), post-recording actions (show completion notification / auto-open folder / minimize to tray) |
| **Captions** | Save a meeting transcript while recording (downloads the model on first use), generate subtitles after recording (on by default), show live captions while recording, caption style (font / size / color / position), live translation and target language |
| **About** | Version, author and project links |

Encoder modes:

- **Automatic**: CPU x264, the most compatible option and the smallest files at a given quality;
- **Hardware (GPU)**: detects and uses Intel QSV, NVIDIA NVENC or AMD AMF. CPU usage while recording drops significantly, and it uses the same capped constant-quality recipe as the compressor, so file sizes stay close to a compressed recording (still somewhat larger than x264 at equal quality). If no working GPU encoder is found, recording stops before capture starts and asks you to switch back to Automatic or Software;
- **Software**: forces CPU x264, excluding GPU-driver issues.

Theme:

- **Follow system (default)**: reads *Windows Settings → Personalization → Colors → Choose your
  default app mode* and switches the moment Windows does;
- **Light / Dark**: pins the theme regardless of the system;
- The theme covers the whole app (main window, settings, compressor, window picker, toasts, every
  dialog) and applies without a restart.

Dialogs:

- Info, warning and confirmation dialogs are drawn by MeetRec with the same palette as the rest of
  the UI, so dark mode never shows a white system message box;
- The icon colour shows severity: blue = information, amber = warning, red = error;
- The buttons sit at the bottom right. Click them, or press Enter to confirm, Esc to cancel and Tab
  to move between buttons; the ✕ in the top-right corner means the same as cancel.

When a new version is available, the *More* menu offers to check for updates; you can download and
install it, or open the release page. Installing exits MeetRec, replaces the portable files and
restarts. Automatic checks run at most once per calendar day.

## 8. Troubleshooting

### 8.1 The error card

When a recording fails, the main window shows an **error card** with the error code and
explanation plus three actions:

- **Retry** — try again with the current settings;
- **Help** — open the help documentation;
- **Diagnostics** — create a redacted diagnostics package (no recorded content) under
  `Diagnostics\` for support.

### 8.2 Error code reference

| Code | Meaning | What to do |
|---|---|---|
| `VSR-INIT-OS-UNSUPPORTED` | OS too old or not x64 | Move to Windows 10 2004+ x64 / Windows 11 |
| `VSR-INIT-D3D-FAILED` | Direct3D 11 initialization failed | Update the GPU driver; not a Remote Desktop/Sandbox session |
| `VSR-CAPTURE-INIT-FAILED` | Window capture could not start | Target may be closed or protected; pick another window |
| `VSR-CAPTURE-DEVICE-LOST` | GPU device lost mid-recording | Update GPU driver; restart the app and retry |
| `VSR-TARGET-INVALID` / `VSR-TARGET-LOST` | Target window invalid or closed | Select the window again |
| `VSR-ENCODER-UNAVAILABLE` | No usable H.264 encoder | Check GPU driver; run with the bundled ffmpeg |
| `VSR-ENCODER-WRITE-FAILED` / `VSR-FINALIZE-FAILED` | Encoder/mux write error | Check the save location is writable and has space |
| `VSR-TRANSCODE-FAILED` | Compression failed (unreadable source or ffmpeg error) | Check the source plays; create a diagnostics package |
| `VSR-OUTPUT-DISK-LOW` | Disk below the free-space guard | Free space on the output drive |
| `VSR-OUTPUT-NOT-WRITABLE` | Output location not writable | Choose a directory you can write to (e.g. D:\) |
| `VSR-INTERNAL-STATE` | Unexpected internal state | Create a diagnostics package and report |

### 8.3 Common symptoms

| Symptom | Cause | Fix |
|---|---|---|
| No participants' audio in the file | Meeting app uses a different output device than MeetRec | Set *System audio* to the same device the meeting app uses |
| No microphone in the file | Mic toggle off / wrong device / device exclusive to the meeting app | Enable the mic, select the right device, check Windows mic privacy settings |
| Echo of participants in the file | Speakers played back into the microphone | Wear headphones, or record system audio only |
| Level meters not moving | Source muted or wrong device selected | Confirm the device shows signal in Windows sound settings |
| Video freezes | Target window was minimized | Keep the target in a normal (non-minimized) state |
| Black video | DRM-protected or capture-suppressing target | Expected protection behavior; MeetRec never bypasses it |
| Preview black but recording fine | Some protected windows cannot be previewed | Harmless — trust the recorded file |
| exe does not start / SmartScreen blocks | Unsigned binary notice | *More info → Run anyway*; verify the folder was extracted completely |

## 9. Known limitations

- No HDR / H.265 / AV1 / 4K; output is SDR 8-bit H.264 MP4
- Some Windows builds draw a yellow border around captured content; it may be visible in the
  recording (OS behavior)
- Secure desktops (UAC prompts, lock screen) are never captured
- MeetRec never bypasses DRM or app-side capture suppression
- Full list: [known-limitations.md](known-limitations.md)

## 10. FAQ

**Q: Do I need administrator rights?**
A: No. Portable by design; window recording needs no driver at all.

**Q: Does it conflict with the meeting app's cloud recording?**
A: No. MeetRec records locally and independently; cloud recording keeps working alongside.

**Q: How large is a 25-minute 1080p meeting?**
A: In the same range as a Teams cloud recording (tens of MB): x264 capped-CRF spends almost no
bits on static slides while keeping text sharp. Hardware (GPU) mode uses the same constant-
quality recipe, so its files stay close to compressed output.

**Q: Can I record the whole screen instead?**
A: MeetRec focuses on recording exactly one window — nothing outside it (including other
monitors) is captured.

**Q: Will an upgrade lose my settings?**
A: No. Settings live in `%LOCALAPPDATA%\VirtualScreenRecorder\`, independent of the app folder.

**Q: Is English available?**
A: Yes — the UI defaults to the Windows display language; force it in
Settings → General → Language (简体中文 / English).

---

*MeetRec User Manual · When reporting an issue, please attach the diagnostics package created
via *Diagnostics* (it contains no recorded content).*
