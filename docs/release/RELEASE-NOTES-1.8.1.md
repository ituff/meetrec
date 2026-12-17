# MeetRec 1.8.1

Windows 10 2004+ x64 / Windows 11 x64 · 便携版 · 内置 ffmpeg + ffprobe · 无需管理员权限

MeetRec 1.8.1 修正了**非 16:9 窗口录制画面被拉伸变形**的问题：输出画幅仍为预设的 16:9，
窗口画面按原始比例等比缩放并居中，空余部分留黑（上下或左右黑边）。其余功能与 1.8.0 相同。

## 1.8.1 变更

### 非 16:9 窗口等比留黑

- **此前**：任意窗口都直接缩放铺满 16:9 输出画幅。录制 4:3、竖屏或超宽窗口时，文字与人物
  会被横向或纵向拉伸变形。
- **现在**：按窗口原始比例计算最大居中矩形（`AspectFit.h` 的 `FitAspectRect()`），受限制的
  边贴满画幅、另一边按比例缩放，剩余区域填充纯黑。有效内容占满画幅允许的最大面积，
  不裁剪、不拉伸。
- 输出画幅与编码参数不变：Low 1280×720，Standard / High 1920×1080；文件仍为 H.264 + AAC
  MP4，播放、压缩、字幕与更新流程不受影响。
- 适配在 GPU 转换阶段完成（D3D11 Video Processor 的目标矩形 + 输出背景色），不增加 CPU
  拷贝；矩形边界按偶数对齐，避免 NV12 4:2:0 色度错位。
- 录制中途改变窗口大小会自动重新计算留黑区域。
- 16:9 窗口行为与之前完全一致；主界面预览区原本就是等比留黑显示，无需改动。

### 开发 / QA

- `--encode-test` 新增 `--source-size WxH`，可用任意尺寸的合成源验证留黑效果
  （例如 `--source-size 1024x768`）。
- 新增 5 个 `AspectFit.*` 单元测试，单元测试总数 112 → 117。
- 修复 `Transcode.FileAddedAfterFinishedBatchWaitsForStart` 在 CI 上偶发超时：该用例改用
  不可执行的工具桩，不再依赖真实 ffmpeg / ffprobe 的启动与硬件编码器探测耗时。

### 兼容性

- 1.8.0 的 `settings.json`、录制文件、模型目录、SRT/TXT 完全兼容；无新增设置项。
- 版本号 1.8.1.0。

## 验证

- Debug / Release 构建通过（Warning Level 4 + TreatWarningAsError）。
- **117 个单元测试全部通过**。
- `MeetRec.exe --version` 输出 `MeetRec 1.8.1`。
- ffmpeg 后端实测：
  - `--encode-test --preset low --source-size 1024x768` → 输出 1280×720，左右各 160px 纯黑，
    中间 960×720 内容居中；
  - `--encode-test --preset low --source-size 1600x600` → 输出 1280×720，上下各 120px 纯黑，
    内容 1280×480 横向铺满；
  - 黑边区域采样 RGB 均为 0,0,0。
- Media Foundation 回退后端在本机环境不可用（探针帧超时 `0x800705B4`，默认 16:9 源同样
  失败，属既有环境问题）；默认 FFmpeg 后端不受影响。

## 下载与安装

资产：

- `MeetRec-1.8.1-win64-with-ffmpeg.zip`（主程序 + ffmpeg + 转录运行时）
- `SHA256SUMS.txt`

1. 解压主包到一个可写目录（不要只移动 exe）。
2. 双击 `MeetRec.exe`。无需安装、无需管理员。
3. 已有 1.8.0 用户可直接覆盖程序目录，设置与录制文件不受影响。

`ffmpeg.exe`、`ffprobe.exe`、`sherpa-onnx-c-api.dll`、`onnxruntime*.dll` 必须与
`MeetRec.exe` 同目录；程序会自动发现。设置与日志位于
`%LOCALAPPDATA%\VirtualScreenRecorder`。

## 系统要求

- Windows 10 2004 (build 19041) 或更高版本，x64；或 Windows 11 x64
- Direct3D 11 显卡（录制硬件编码需要可用的 QSV / NVENC / AMF，软件编码不需要）
- 不需要管理员权限、不需要 VC++ 运行库、不需要单独安装 ffmpeg

## 已知限制

- 会议软件自身的静音按钮无法被检测；MeetRec 的静音只影响录像，不影响会议。
- 后处理字幕使用混合音轨，不区分「对方 / 我」；需要说话人标签请使用实时转录。
- 实时翻译使用 Bing/Edge 免费公共接口，可能受网络、限流或服务调整影响；失败时保留原文。
- 托盘图标为位图，未做深色变体；实时字幕浮层的颜色仍由用户单独配置，不参与主题。
- 完整清单见 `docs/known-limitations.md`。
