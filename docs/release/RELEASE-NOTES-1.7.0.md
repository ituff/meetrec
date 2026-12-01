# MeetRec 1.7.0

Windows 10 2004+ x64 / Windows 11 x64 · 便携版 · 内置 ffmpeg + ffprobe · 无需管理员权限

MeetRec 1.7.0 新增**「录制结束后自动生成字幕」**：会议期间完全不做语音识别，录制完成后再
从 MP4 音轨生成 `.srt`/`.txt`；实时转录与实时字幕的现有行为保持不变。

## 1.7.0 变更

### 录制结束后自动生成字幕（新）

- 新设置：**设置 → 字幕 → 录制结束后自动生成字幕**（默认关闭）。
- 开启且未开启实时转录时，录制期间不启动语音识别，会议不会因为转录占用 CPU。MP4
  完成后，程序用内置 ffmpeg 解码录像音轨，复用 Silero VAD + SenseVoiceSmall int8，
  在后台生成与录像同名的 `<录制名>.srt` 和 `<录制名>.txt`。
- 结果卡会显示**已排队 / 正在后台生成… N% / 字幕已生成 / 未识别到语音 / 生成失败**；
  完成和失败会显示通知（失败详情写入日志）。
- 新录制开始后后台任务自动暂停，录制始终优先；正常退出会取消未完成的任务并清理
  `.partial.srt` 临时文件。
- **同时开启「录制时生成本地转录稿」时保持现状**：由实时会话在停止时生成字幕，后处理
  任务不会重复执行，也不会产生 `-1` 文件。
- 后处理使用录像中的**混合音轨**（系统声音 + 麦克风），无法再区分声源，因此这类字幕
  不标注「对方 / 我」；需要说话人标签时请使用实时转录。
- 原中文选项「录制后生成会议转录稿」更名为「录制时生成本地转录稿」，避免与新选项混淆。

### 开发/QA

- 新增 `MeetRec.exe --transcribe-recording <mp4> [--model DIR] [--out BASE]
  [--lang zh|en] [--service]`，可无界面验证后处理链路。
- `--dev-record-window` 支持 `--post-transcript`，在录制结束后自动执行后处理
  （同时指定 `--transcript` 时以实时转录为准）；仅虚拟显示器使用的 `--dev-record`
  模式已移除。
- 新增 ffmpeg PCM 提取参数构建、无说话人标签的 TranscriptStore 模式、离线阻塞推流与
  `PostTranscriptService` 后台队列。

### 构建与安装

- 移除 `VirtualDisplayDriver` 项目、`--dev-record` 虚拟显示器分支、安装器驱动 payload
  和 `-SkipDriver` 构建开关。产品只使用窗口捕获，构建不再需要 WDK。
- 删除驱动专用的签名/安装脚本（`testsign.ps1`、`install-driver.ps1`、
  `remove-driver.ps1`、`install-driver-toolset.ps1`）。

### 兼容性

- 1.6.x 的 `settings.json`、录制文件、模型目录、SRT/TXT 完全兼容；新字段
  `generateTranscriptAfterRecording` 缺省为 `false`。
- 不改变实时转录、实时字幕、翻译、模型下载、压缩和更新流程。
- 版本号 1.7.0.0。

## 验证

- Release / Debug 构建通过（Warning Level 4 + TreatWarningAsError）。
- **126 个单元测试全部通过**，覆盖设置优先级、无说话人标签的 SRT/TXT、ffmpeg 参数构建。
- 25 秒与 11 秒真实语音录像：`--transcribe-recording` 生成 SRT/TXT，无「对方 / 我」
  前缀，临时 PCM 已清理；`--service` 后台队列路径同样通过。
- `--dev-record-window --audio --post-transcript` 验证了停止后自动入队并执行（测试机
  回环无声音，该次正确走「未识别到语音」分支）。
- 设置页截图、README、中英文用户手册、`known-limitations.md` 和 ADR-009 已同步更新。

## 下载与安装

资产：

- `MeetRec-1.7.0-win64-with-ffmpeg.zip`（主程序 + ffmpeg + 转录运行时）
- `SHA256SUMS.txt`

1. 解压主包到一个可写目录（不要只移动 exe）。
2. 双击 `MeetRec.exe`。无需安装、无需管理员、无需虚拟显示器驱动。
3. 在「设置 → 字幕」中按需开启实时转录或「录制结束后自动生成字幕」，并启用系统声音或
   麦克风。首次开启会由程序内下载语音模型（约 155 MB，带进度条和取消）。
4. 离线环境可手动把模型文件放到 `models\sensevoice\`，或用 `VSR_SPEECH_MODEL_DIR`
   指向已有的模型目录。

`ffmpeg.exe`、`ffprobe.exe`、`sherpa-onnx-c-api.dll`、`onnxruntime*.dll` 必须与
`MeetRec.exe` 同目录；程序会自动发现。设置与日志位于
`%LOCALAPPDATA%\VirtualScreenRecorder`。

## 系统要求

- Windows 10 2004 (build 19041) 或更高版本，x64；或 Windows 11 x64
- Direct3D 11 显卡（录制硬件编码需要可用的 QSV / NVENC / AMF，软件编码不需要）
- 不需要管理员权限、不需要 VC++ 运行库、不需要单独安装 ffmpeg

## 已知限制

- 后处理字幕使用混合音轨，不区分「对方 / 我」；需要说话人标签请使用实时转录。
- 后处理任务在 MeetRec 进程内运行：退出程序会取消任务；崩溃可能留下 `.partial.srt`
  或临时 `.pcm` 文件。
- 后处理大约需要录像时长的 1/9.5（实测 RTF）；新录制开始时会自动暂停。
- 字幕为句级，不是逐字实时；连续发言最多 10 秒强制断句。
- 实时翻译使用 Bing/Edge 免费公共接口，可能受网络、限流或服务调整影响；失败时保留原文。
