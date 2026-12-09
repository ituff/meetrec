# MeetRec 1.7.1

Windows 10 2004+ x64 / Windows 11 x64 · 便携版 · 内置 ffmpeg + ffprobe · 无需管理员权限

MeetRec 1.7.1 是维护版本：**录制、音频、字幕、压缩与更新的行为均与 1.7.0 相同**。
本次清理了虚拟显示器驱动路线留下的死代码，修正诊断信息与构建脚本中的若干问题，并正式以
GNU GPL v3 发布。

## 1.7.1 变更

### 许可证

- 项目改为 **GNU GPL v3** 发布；便携包附带完整许可证文本，安装器显示许可页。

### 修复

- **诊断包版本号错误**：诊断信息中的应用版本此前硬编码为 `1.1.0.0`，现报告真实版本。
- **首次音频日志缺失**：`AUDIO_FIRST_CHUNK` 此前每个进程只记录一次，第二次录制起不再出现；
  现改为每次录制记录一次。
- **CI 偶发挂起**：修复首次构建拉取 sherpa-onnx 运行时在解压阶段挂起的问题（改用 7z 解压）。

### 清理（无行为变化）

- 删除虚拟显示器驱动路线遗留的代码：`SoftwareDisplayDevice`、`VirtualDisplayIdentity`、
  `TopologyWatcher`、`FindVirtualMonitor` / `VerifyVirtualMonitorActive`、窗口搬移与还原
  （`WindowPlacement`）以及弹窗跟踪（`PopupTracker`）。窗口录制是唯一录制路线，这些代码
  自 1.7.0 起已无调用方。
- 诊断包的显示器条目不再输出恒为 `false` 的 `isVirtual`，以及恒为 `unknown` 的
  `virtualDisplayDriverPresent`。
- 应用清单中的 `assemblyIdentity` 版本由 `1.1.0.0` 更新为 `1.7.1.0`。
- `scripts/test.ps1` 不再传 `/restore`（项目无 NuGet 依赖，离线或 CI 环境下会卡住）。

### 测试

- 移除 18 个针对已删除代码的用例，新增 4 个屏幕角落定位用例，**共 112 项单元测试**。

### 兼容性

- 1.7.0 的 `settings.json`、录制文件、模型目录、SRT/TXT 完全兼容；无新增设置项。
- 不改变实时转录、录后字幕、翻译、模型下载、压缩和更新流程。
- 版本号 1.7.1.0。

## 验证

- Debug / Release 构建通过（Warning Level 4 + TreatWarningAsError）。
- **112 个单元测试全部通过**。
- `MeetRec.exe --version` 输出 `MeetRec 1.7.1`。
- 便携包内容与 1.7.0 一致（应用 + ffmpeg/ffprobe + 转录运行时 + 许可证），仅版本号更新。

## 下载与安装

资产：

- `MeetRec-1.7.1-win64-with-ffmpeg.zip`（主程序 + ffmpeg + 转录运行时）
- `SHA256SUMS.txt`

1. 解压主包到一个可写目录（不要只移动 exe）。
2. 双击 `MeetRec.exe`。无需安装、无需管理员、无需虚拟显示器驱动。
3. 已有 1.7.0 用户可直接覆盖程序目录，设置与录制文件不受影响。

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
- 完整清单见 `docs/known-limitations.md`。
