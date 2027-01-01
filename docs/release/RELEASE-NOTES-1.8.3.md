# MeetRec 1.8.3

Windows 10 2004+ x64 / Windows 11 x64 · 便携版 · 内置 ffmpeg + ffprobe · 无需管理员权限

MeetRec 1.8.3 是修复版本：让**通义千问（阿里云百炼）**的云端语音转文字与语音合成真正可用，
修复长会议总结被思考模型耗尽输出预算而失败的问题，修复离线压缩在特定 16 kHz 单声道音频上
卡死的问题，并修复录制尾部静音导致云端字幕整单失败的问题。其余功能与 1.8.2 相同。

## 1.8.3 变更

### 通义千问（DashScope / 百炼）原生接口适配

- 百炼 compatible-mode 没有 OpenAI 的 `/audio/transcriptions` 与 `/audio/speech`（实测均
  404）。识别到 `dashscope*.aliyuncs.com` / `*.maas.aliyuncs.com` 端点后自动改走原生
  `/api/v1/services/aigc/multimodal-generation/generation`：
  - **语音转文字**（如 `qwen-audio-3.0-asr-flash`）：WAV 以 base64 data URI 上传；单次请求
    上限 5 分钟，云端分块由 10 分钟改为 **240 秒**；解析 `output.text` 与
    `output.choices[].message.content`。
  - **语音合成**（如 `qwen3-tts-flash`）：按模型选择音色（默认 Cherry，cosyvoice 系列用
    longanyang），解析 `output.audio.data`（base64）或下载 `output.audio.url`。
- 其他 OpenAI 兼容供应商（OpenAI / DeepSeek / 硅基流动等）行为不变。

### 会议总结稳定性

- 思考模型（如 `deepseek-v4.1-flash`）会把输出预算耗在隐藏推理上，返回 HTTP 200 但
  `content` 为空、`finish_reason=length`，此前整场总结因此失败。现在：
  - 对 DashScope 端点发送 `enable_thinking: false`（默认关闭思考，设置项
    `aiAllowThinking`）；
  - 长稿按上下文窗口预算分块（设置项 `aiContextWindow`，默认 128K tokens，按中英文字数
    保守估算），map 块输出预算 900 → 2048、最终 2200 → 4096 tokens；
  - 空内容且 `finish_reason=length` 时自动加倍输出预算重试（有上限）；
  - 解析 `reasoning_content` 与 `finish_reason`，错误信息区分「思考耗尽预算」「被 token
    上限截断」「无文本」。
- 字幕已写出、仅总结失败时，仍保持「字幕成功 + 总结失败」的独立提示，不影响字幕文件。

### 离线压缩卡死修复

- ffmpeg 9.1 默认的 twoloop AAC 编码器在特定 16 kHz 单声道语音样本上会死循环（进程 100%
  CPU、输出不再增长、可挂数小时）。压缩任务改用 `-aac_coder fast`（语音码率下听感等价）。
- 新增转码进度看门狗：ffmpeg 连续 3 分钟没有进度行即终止并判定失败（日志
  `JOB_STALLED`），不再无限等待；该失败不会触发 QSV → x264 回退。

### 云端字幕静音修复

- 录屏在会议结束后继续录到的静音尾巴，会让 240 秒分块的最后一块成为纯静音；DashScope 对
  无语音音频返回 HTTP 400（响应体为空 `{}`），此前会把整单字幕判为失败，并丢弃已识别完的
  前 11 块结果。
- 现在：
  - 分块前从尾部按 1 秒窗口回溯，裁掉最后一个语音窗口之后的静音（保留 3 秒余量；孤立的
    点击声不算语音）；
  - 整块数字静音的块跳过不上传（日志 `POST_TRANSCRIPT_CHUNK_SKIPPED`）；
  - 接口对近静音块返回 400/422 时按「该块无语音」跳过，不拖垮整个任务；
  - 全部无语音时与本地识别一致提示「未识别到语音」，而不是报字幕生成失败；
  - 失败信息带 `chunk N/M`；空 `{}` 错误体显示为 `the server returned no error detail.`。
- 解码后的临时 PCM 从录像目录移到 `%TEMP%\MeetRec\`（避免 45 分钟录像约 87 MB 的临时文件
  被 OneDrive 同步）；任务开始前清理同名残留，删除失败写入日志
  （`POST_TRANSCRIPT_TEMP_LEFTOVER`）。

### 开发 / QA

- 新增 `ai::MeasurePcm16` / `IsSilentPcm16` / `IsSpeechWindowPcm16` 纯函数及对应单测；
  `TranscodeTests` 断言压缩参数包含 `-aac_coder fast`。
- 单元测试 135 → **139**。
- 录后字幕任务把 `aiContextWindow` / `aiAllowThinking` 传入总结调用。

### 兼容性

- 1.8.2 的 `settings.json` 完全兼容：新增的 `aiContextWindow`（默认 128000）与
  `aiAllowThinking`（默认 false）缺省即默认值，不覆盖既有设置。
- 1.8.2 及更早的录制文件、SRT/TXT、模型目录均可继续使用。
- 版本号 1.8.3.0。

## 验证

- Debug / Release 构建通过（Warning Level 4 + TreatWarningAsError）。
- **139 个单元测试全部通过**。
- 通义千问真实端点实测：35.1 / 14.8 / 35.6 分钟录像分别产出 395 / 168 / 372 段字幕与会议
  总结；`qwen-audio-3.0-asr-flash` 原生转录与 `qwen3-tts-flash` 合成均返回 200。
- 静音修复实测（同一失败录像的音频）：30s 语音 + 250s 静音 → 裁尾后单块成功；30s 语音 +
  490s 静音 + 40s 语音 + 120s 静音 → 3 块中第 2 块跳过、其余成功且时间轴偏移正确；60s
  全静音 → 提示未识别到语音、0 次上传；真实尾部 300.4s（含末尾点击声）→ 单块 39 段成功。
- 压缩修复实测：890s 录像 2 分钟压完（修复前挂起 40 分钟以上），QSV 与 x264 均正常。
- 会议总结实测：DashScope `deepseek-v4.1-flash` 加 `enable_thinking:false` 后单块总结数秒
  完成，不再出现空内容失败。

## 下载与安装

资产：

- `MeetRec-1.8.3-win64-with-ffmpeg.zip`（主程序 + ffmpeg + 转录运行时）
- `SHA256SUMS.txt`

1. 解压主包到一个可写目录（不要只移动 exe）。
2. 双击 `MeetRec.exe`。无需安装、无需管理员。
3. 已有 1.8.2 用户可直接覆盖程序目录，设置与录制文件不受影响。

`ffmpeg.exe`、`ffprobe.exe`、`sherpa-onnx-c-api.dll`、`onnxruntime*.dll` 必须与
`MeetRec.exe` 同目录；程序会自动发现。设置与日志位于
`%LOCALAPPDATA%\VirtualScreenRecorder`。

## 系统要求

- Windows 10 2004 (build 19041) 或更高版本，x64；或 Windows 11 x64
- Direct3D 11 显卡（录制硬件编码需要可用的 QSV / NVENC / AMF，软件编码不需要）
- 不需要管理员权限、不需要 VC++ 运行库、不需要单独安装 ffmpeg
- 云端 AI 功能需自备兼容 OpenAI 协议的端点与密钥；本地字幕/翻译无需网络

## 已知限制

- 会议软件自身的静音按钮无法被检测；MeetRec 的静音只影响录像，不影响会议。
- 后处理字幕使用混合音轨，不区分「对方 / 我」；需要说话人标签请使用实时转录。
- 云端字幕的句级时间轴按块内字数比例分配（DashScope 原生接口只返回整段文本），长块内
  时间可能有偏差。
- 实时翻译使用 Bing/Edge 免费公共接口，可能受网络、限流或服务调整影响；失败时保留原文。
- 云端 AI 的可用性与费用取决于所选供应商，长会议可能产生较大请求量。
- 托盘图标为位图，未做深色变体；实时字幕浮层的颜色仍由用户单独配置，不参与主题。
- 完整清单见 `docs/known-limitations.md`。
