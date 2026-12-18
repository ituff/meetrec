#include "Localization.h"

#include <windows.h>

#include <array>
#include <cstdint>
#include <cwchar>

namespace vsr::app::i18n {

namespace {

struct Entry {
    Str id;
    const wchar_t* text;
};

// Chinese (Simplified) is the primary product language; English keeps the same
// information structure rather than mirroring Chinese word order.
constexpr Entry kZh[] = {
    {Str::AppName, L"MeetRec"},
    {Str::AppTagline, L"会议与演示的窗口录制器"},

    {Str::Settings, L"设置"},
    {Str::More, L"更多"},
    {Str::Minimize, L"最小化"},
    {Str::Maximize, L"最大化"},
    {Str::Restore, L"还原"},
    {Str::Close, L"关闭"},
    {Str::About, L"关于"},
    {Str::Exit, L"退出"},

    {Str::SectionTarget, L"选择要录制的窗口"},
    {Str::SectionTargetActive, L"录制的窗口"},
    {Str::ChangeWindow, L"更换..."},
    {Str::SectionAudio, L"音频设置"},
    {Str::AudioHelp, L"如何选择?"},
    {Str::SectionOther, L"其他设置"},
    {Str::RecordSystemAudio, L"录制系统声音（对方的声音）"},
    {Str::RecordMicrophone, L"录制麦克风（我的声音）"},
    {Str::Quality, L"画质"},
    {Str::SaveLocation, L"保存位置"},
    {Str::Preview, L"预览"},
    {Str::ShowPreview, L"显示预览"},
    {Str::PreviewHint, L"这是所选窗口的预览画面，录制时不会包含其他窗口。"},
    {Str::MinimizeHint, L"提示：请不要最小化目标窗口，最小化会导致录制画面冻结。"},
    {Str::AudioDeviceHint, L"请选择会议软件正在使用的麦克风；建议戴耳机，外放会产生回声。"},
    {Str::AudioNoDevices, L"没有检测到声音设备，可以继续录制视频。"},

    {Str::NoTarget, L"未选择窗口"},
    {Str::ChooseWindow, L"选择窗口"},
    {Str::NoWindows, L"还没有可录制的窗口。先打开会议或演示窗口，再加入会议。"},
    {Str::Rescan, L"重新扫描"},
    {Str::TargetUnavailable, L"这个窗口已不可用，请重新选择。"},
    {Str::TargetPickerTitle, L"选择要录制的窗口"},
    {Str::TargetPickerHint, L"选择会议或演示所在的窗口；录制画面不会包含其他窗口。"},
    {Str::TargetPickerSearch, L"搜索窗口或应用..."},
    {Str::TargetPickerEmpty, L"没有找到可录制的窗口。先打开会议或演示窗口，再重新扫描。"},
    {Str::TargetPickerNoMatch, L"没有匹配的窗口"},
    {Str::TargetPickerSelect, L"选择此窗口"},
    {Str::TargetPickerCancel, L"取消"},
    {Str::TargetPickerFilter, L"只看会议应用"},
    {Str::TargetPickerNoMeetingApps,
     L"没有找到会议应用窗口。先加入会议，或关闭筛选查看所有窗口。"},

    {Str::QualityLow, L"流畅 (720p, 30 FPS)"},
    {Str::QualityStandard, L"标准 (1080p, 30 FPS)"},
    {Str::QualityHigh, L"高清 (1080p, 60 FPS)"},

    {Str::Ready, L"已就绪"},
    {Str::ReadyHint, L"选择窗口并检查音频设置后，点击开始录制。"},
    {Str::ReadyNoTargetHint, L"请选择一个要录制的窗口，然后开始录制。"},
    {Str::Recording, L"正在录制"},
    {Str::Paused, L"已暂停"},
    {Str::PausedHint, L"暂停期间不会录制，点击“继续”恢复。"},
    {Str::Preparing, L"准备中..."},
    {Str::PreparingHint, L"正在准备窗口和编码器，请稍候。"},
    {Str::Saving, L"正在保存..."},
    {Str::SavingHint, L"正在完成文件写入，请稍候。"},
    {Str::StartRecording, L"开始录制"},
    {Str::Pause, L"暂停"},
    {Str::Resume, L"继续录制"},
    {Str::StopAndSave, L"结束并保存"},
    {Str::MuteMicrophone, L"静音录制麦克风"},
    {Str::UnmuteMicrophone, L"取消录制麦克风静音"},
    {Str::MicMutedHint, L"录制中已静音：不会录入你的声音（不影响会议）"},
    {Str::MicSystemMutedHint, L"Windows 已静音麦克风：录像中不会录入你的声音"},
    {Str::MicUnmutedHint, L"录制麦克风已开启：录像会继续录入你的声音"},
    {Str::PreviewOff, L"预览已关闭"},
    {Str::PreviewEmpty, L"选择窗口后显示预览"},
    {Str::PreviewLoading, L"正在准备预览..."},
    {Str::PreviewRecordingEmpty, L"录制开始后显示预览"},
    {Str::PreviewUnavailable, L"无法预览此窗口，录制不会受影响。"},
    {Str::DefaultDevicePrefix, L"默认"},
    {Str::DefaultDeviceLabel, L"默认 - %s"},
    {Str::SampleRateLabel, L"%s kHz，%s 声道"},

    {Str::RecordingComplete, L"录制已完成!"},
    {Str::ResultSavedHint, L"文件已保存到指定位置。"},
    {Str::FileName, L"文件名"},
    {Str::Duration, L"时长"},
    {Str::FileSize, L"大小"},
    {Str::SavedIn, L"保存位置"},
    {Str::OpenFile, L"打开文件"},
    {Str::OpenFolder, L"打开文件夹"},
    {Str::RecordAgain, L"再录制一个"},
    {Str::StoppedTitle, L"录制已停止"},
    {Str::StoppedHint, L"已录内容已保存。"},
    {Str::StoppedErrorTitle, L"录制已停止，文件已保存"},
    {Str::StoppedErrorHint, L"发生了错误，已录内容已保存。"},
    {Str::NotSavedHint, L"没有生成可用的录制文件。"},

    {Str::RecordingFailed, L"录制失败"},
    {Str::StartFailedHint, L"无法启动录制，请检查窗口是否有效，以及音频设备是否可用。"},
    {Str::ErrorCodeLabel, L"错误码"},
    {Str::ErrorDetailLabel, L"详细信息"},
    {Str::ViewHelp, L"查看帮助"},
    {Str::CreateDiagnostics, L"创建诊断包..."},
    {Str::Retry, L"重试"},
    {Str::DiagnosticsCreated, L"诊断包已创建"},
    {Str::DiagnosticsCreatedBody, L"诊断包已保存到：\n%s"},
    {Str::DiagnosticsFailed, L"无法创建诊断包"},
    {Str::DiagnosticsFailedBody, L"日志位于：%s"},
    {Str::HelpTitle, L"录制帮助"},
    {Str::HelpBody,
     L"· 录制期间不要最小化目标窗口，否则画面可能冻结。\n"
     L"· 请选择会议软件“设置 → 设备”里正在使用的麦克风。\n"
     L"· 建议戴耳机；外放会让双方声音产生回声。\n"
     L"· 录制可以随时暂停，暂停期间不会录制。\n"
     L"· 结束录制后，文件会保存到主界面显示的保存位置。"},
    {Str::ErrorSavedTitle, L"录制已停止，文件已保存"},
    {Str::ErrorSavedHint, L"发生了错误，已录内容已保存。"},
    {Str::EmptyRecordingHint, L"没有录到画面，文件可能无法播放。请换一个窗口重试。"},

    {Str::ErrInitOsUnsupportedTitle, L"系统版本不受支持"},
    {Str::ErrInitOsUnsupportedBody, L"MeetRec 需要 Windows 10 2004 (x64) 或更高版本。"},
    {Str::ErrInitDriverMissingTitle, L"无法连接录制显示器"},
    {Str::ErrInitDriverMissingBody, L"窗口录制不需要虚拟显示器。请重新选择窗口后重试。"},
    {Str::ErrInitD3dTitle, L"无法初始化图形设备"},
    {Str::ErrInitD3dBody, L"请更新显卡驱动，然后重试。"},
    {Str::ErrDisplayNotFoundTitle, L"找不到录制显示器"},
    {Str::ErrDisplayNotFoundBody, L"请重新选择窗口后重试。"},
    {Str::ErrDisplayDisconnectedTitle, L"录制显示器已断开"},
    {Str::ErrDisplayDisconnectedBody, L"录制已停止，已录内容已保存。"},
    {Str::ErrTargetInvalidTitle, L"窗口不可用"},
    {Str::ErrTargetInvalidBody, L"所选窗口已关闭或不可见，请重新选择窗口。"},
    {Str::ErrTargetLostTitle, L"窗口已关闭"},
    {Str::ErrTargetLostBody, L"录制的窗口被关闭，录制已停止，已录内容已保存。"},
    {Str::ErrCaptureInitTitle, L"无法开始画面捕获"},
    {Str::ErrCaptureInitBody, L"请换一个窗口重试，或重新启动 MeetRec。"},
    {Str::ErrDeviceLostTitle, L"图形设备已重置"},
    {Str::ErrDeviceLostBody, L"录制已停止，已录内容已保存。如问题反复出现，请更新显卡驱动。"},
    {Str::ErrEncoderUnavailableTitle, L"没有可用的视频编码器"},
    {Str::ErrEncoderUnavailableBody, L"请更新显卡驱动，或在设置中改用软件编码，然后重试。"},
    {Str::ErrWriteFailedTitle, L"编码器停止响应"},
    {Str::ErrWriteFailedBody, L"录制已安全停止，已录内容已保留。"},
    {Str::ErrOutputNotWritableTitle, L"保存位置不可写"},
    {Str::ErrOutputNotWritableBody, L"请选择一个你拥有写入权限的文件夹。"},
    {Str::ErrDiskLowTitle, L"磁盘空间不足"},
    {Str::ErrDiskLowBody, L"请清理磁盘空间，或更换保存位置后重试。"},
    {Str::ErrFinalizeTitle, L"文件保存失败"},
    {Str::ErrFinalizeBody, L"录制文件未能完成收尾，临时文件已保留。"},
    {Str::ErrInternalTitle, L"操作暂时不可用"},
    {Str::ErrInternalBody, L"请稍后重试；如问题持续，请创建诊断包。"},

    {Str::SettingsTitle, L"设置"},
    {Str::NavGeneral, L"常规"},
    {Str::NavAudio, L"音频"},
    {Str::NavRecording, L"录制"},
    {Str::NavAbout, L"关于"},
    {Str::SaveLocationLabel, L"保存位置"},
    {Str::FileNameFormat, L"文件名格式"},
    {Str::FileNameFormatNote, L"文件名根据录制开始时间自动生成。"},
    {Str::AfterRecording, L"录制完成后"},
    {Str::ShowCompletionNotification, L"显示完成通知"},
    {Str::AutoOpenOutputFolder, L"自动打开文件所在文件夹"},
    {Str::MinimizeToTray, L"最小化到系统托盘"},
    {Str::MinimizeToTrayNote, L"关闭录制窗口时继续在后台录制。"},
    {Str::InterfaceLanguage, L"界面语言"},
    {Str::SettingsTheme, L"外观主题"},
    {Str::ThemeSystem, L"跟随系统"},
    {Str::ThemeLight, L"浅色"},
    {Str::ThemeDark, L"深色"},
    {Str::LanguageSystem, L"跟随系统"},
    {Str::LanguageChinese, L"中文（简体）"},
    {Str::LanguageEnglish, L"English"},
    {Str::AudioSettingsHint, L"选择新录制默认使用的声音来源。会议软件可能有自己的设备选择。"},
    {Str::AudioSystemDefault, L"默认录制系统声音"},
    {Str::AudioMicDefault, L"默认录制麦克风"},
    {Str::RecordingSettingsHint,
     L"选择视频质量和编码方式。自动使用 x264，兼容性最好；硬件编码用 GPU 降低 CPU 占用，使用与压缩相同的恒定质量码控，体积接近。"},
    {Str::Encoder, L"编码方式"},
    {Str::EncoderAuto, L"自动（推荐）"},
    {Str::EncoderHardware, L"硬件编码（GPU）"},
    {Str::EncoderSoftware, L"软件编码（兼容性最好）"},
    {Str::CaptureCursor, L"录制鼠标指针"},
    {Str::PreviewDefault, L"默认显示预览"},
    {Str::AboutVersion, L"版本"},
    {Str::AboutBuild, L"构建"},
    {Str::AboutMadeFor, L"会议与演示的窗口录制器。所有内容都保存在本机。"},
    {Str::AboutAuthor, L"作者"},
    {Str::AboutDiagnostics, L"创建诊断包..."},
    {Str::AboutLogs, L"打开日志文件夹"},
    {Str::AboutLicense, L"以 GPL-3.0 许可证开源发布。完全本地录制，不上传任何内容。"},
    {Str::SettingsSaved, L"设置已保存"},
    {Str::BrowseEllipsis, L"浏览..."},
    {Str::Apply, L"应用"},

    {Str::TrayOpen, L"显示主窗口"},
    {Str::TrayStop, L"停止录制"},
    {Str::TrayPause, L"暂停录制"},
    {Str::TrayResume, L"继续录制"},
    {Str::TraySettings, L"设置..."},
    {Str::TrayHelp, L"帮助..."},
    {Str::TrayExit, L"退出"},
    {Str::TrayRecordingElapsed, L"录制中 %s"},
    {Str::TrayPausedElapsed, L"已暂停 %s"},
    {Str::TrayReady, L"MeetRec - 就绪"},
    {Str::TrayError, L"MeetRec - 出错"},
    {Str::TrayRecordingTooltip, L"MeetRec - 正在录制 %s"},
    {Str::TrayPausedTooltip, L"MeetRec - 已暂停 %s"},
    {Str::TrayErrorTooltip, L"MeetRec - 录制出错"},
    {Str::ToastRecordingTitle, L"正在录制"},
    {Str::ToastSavedTitle, L"录制已保存"},
    {Str::ToastPausedTitle, L"已暂停"},
    {Str::ToastMicMutedTitle, L"录制麦克风已静音"},
    {Str::ToastMicUnmutedTitle, L"录制麦克风已开启"},
    {Str::ToastSubtitlesTitle, L"字幕已生成"},
    {Str::ToastSubtitlesBody, L"已保存在录像旁。"},
    {Str::ToastSubtitlesNoSpeechTitle, L"未识别到语音"},
    {Str::ToastSubtitlesNoSpeechBody, L"没有识别到可用的语音。"},
    {Str::ToastSubtitlesFailedTitle, L"字幕生成失败"},
    {Str::ToastSubtitlesFailedBody, L"详情见日志。"},
    {Str::ToastInfoClose, L"关闭通知"},

    {Str::ConfirmCloseRecordingTitle, L"录制正在进行"},
    {Str::ConfirmCloseRecordingBody, L"结束录制并关闭窗口吗？已录内容会先保存。"},
    {Str::ConfirmExitRecordingTitle, L"退出 MeetRec"},
    {Str::ConfirmExitRecordingBody,
     L"录制正在进行。结束录制、保存文件并退出吗？退出后无法继续录制。"},
    {Str::ConfirmExitPreparingBody, L"正在准备录制。退出会取消本次录制，确定吗？"},
    {Str::NoTargetPrompt, L"请选择一个窗口"},
    {Str::NoTargetPromptBody, L"请先选择要录制的窗口。"},
    {Str::CannotStartTitle, L"无法开始录制"},
    {Str::DeviceHintTitle, L"选择会议正在使用的声音设备"},
    {Str::DeviceHintBody,
     L"会议软件（Teams、Zoom、腾讯会议等）可能有自己的设备选择，\n"
     L"它不一定和 Windows 默认设备相同。\n\n"
     L"请打开会议软件的“设置 → 设备”，确认它正在使用的麦克风，\n"
     L"然后在主界面选择同一个设备。建议戴耳机，避免回声。\n"
     L"录制中按 Ctrl+Alt+M 只静音录像中的麦克风，不影响会议软件。"},
    {Str::PathInvalidTitle, L"保存位置不可用"},
    {Str::PathInvalidBody, L"请选择一个存在且可写的文件夹。"},
    {Str::SavingCloseBlocked, L"正在保存录制，请稍候。"},
    {Str::ConfirmClosePostTranscriptTitle, L"字幕正在生成"},
    {Str::ConfirmClosePostTranscriptBody,
     L"字幕仍在后台生成中，现在关闭 MeetRec 会中止本次字幕生成。\n"
     L"已保存的录制视频不受影响。\n\n确定要关闭吗？"},

    {Str::BrowseForFolder, L"选择保存位置"},
    {Str::NotAvailable, L"-"},
    {Str::Loading, L"加载中..."},
    {Str::Ellipsis, L"..."},

    {Str::CompressMenu, L"压缩视频..."},
    {Str::CompressTitle, L"压缩视频"},
    {Str::CompressAdd, L"添加视频..."},
    {Str::CompressClear, L"清空列表"},
    {Str::CompressEmptyTitle, L"还没有添加视频"},
    {Str::CompressEmptyHint,
     L"把以前录制的视频拖到这里，或点击“添加视频”。输出为 H.264 MP4，原文件不会被修改。"},
    {Str::CompressEmptyHintSubtitles,
     L"把要生成字幕的视频拖到这里，或点击“添加视频”。字幕保存为同目录的 .srt / .txt。"},
    {Str::CompressQuality, L"画质"},
    {Str::CompressQualityLow, L"流畅"},
    {Str::CompressQualityStandard, L"标准"},
    {Str::CompressQualityHigh, L"高清"},
    {Str::CompressTask, L"任务"},
    {Str::CompressTaskCompress, L"仅压缩视频"},
    {Str::CompressTaskSubtitles, L"仅生成字幕"},
    {Str::CompressTaskBoth, L"压缩并生成字幕"},
    {Str::CompressTaskHintSubtitles,
     L"字幕写入视频同目录（.srt / .txt），识别在本机完成。"},
    {Str::CompressTaskHintBoth, L"先压缩，再为压缩后的视频生成字幕。"},
    {Str::CompressResolution, L"分辨率"},
    {Str::CompressResKeep, L"保持原分辨率"},
    {Str::CompressRes720, L"720p（更小）"},
    {Str::CompressRes1080, L"1080p"},
    {Str::CompressHardware, L"硬件加速"},
    {Str::CompressHardwareHint, L"硬件加速已开启：速度更快，输出文件可能更大。"},
    {Str::CompressOutput, L"输出位置"},
    {Str::CompressOutputSame, L"与源文件相同的文件夹"},
    {Str::CompressOutputChoose, L"更改..."},
    {Str::CompressOutputReset, L"恢复默认"},
    {Str::CompressChooseFolder, L"选择输出文件夹"},
    {Str::CompressStart, L"开始压缩"},
    {Str::CompressStartSubtitles, L"开始转字幕"},
    {Str::CompressStartBoth, L"开始处理"},
    {Str::CompressResume, L"继续压缩"},
    {Str::CompressCancel, L"取消当前任务"},
    {Str::CompressQueued, L"等待中"},
    {Str::CompressProbing, L"读取信息..."},
    {Str::CompressRunning, L"压缩中 %s"},
    {Str::CompressDone, L"已完成"},
    {Str::CompressFailedLabel, L"失败"},
    {Str::CompressSubtitlesQueued, L"等待生成字幕"},
    {Str::CompressSubtitlesRunning, L"生成字幕 %s%"},
    {Str::CompressSubtitlesDone, L"字幕已生成"},
    {Str::CompressSubtitlesNoSpeech, L"未识别到语音"},
    {Str::CompressSubtitlesFailed, L"字幕生成失败"},
    {Str::CompressNoModel,
     L"未安装语音模型，无法生成字幕。请在“设置 → 字幕”中下载模型。"},
    {Str::CompressOpenFile, L"打开文件"},
    {Str::CompressOpenFolder, L"打开文件夹"},
    {Str::CompressSizeChange, L"%s → %s"},
    {Str::CompressRemove, L"移除"},
    {Str::CompressEstimate, L"预计输出不超过 %s"},
    {Str::CompressTotalEstimate, L"%s 个文件 · 预计输出不超过 %s"},
    {Str::CompressSmallSource, L"源文件码率已经较低，压缩收益可能有限。"},
    {Str::CompressProbeFailed, L"无法读取文件信息，仍可尝试压缩。"},
    {Str::CompressNoFfmpeg,
     L"找不到可用的 ffmpeg.exe，无法压缩。请把它放在 MeetRec.exe 旁边。"},
    {Str::CompressRecordingHint, L"录制进行中，压缩暂不可用。"},
    {Str::CompressCloseRunningTitle, L"正在压缩"},
    {Str::CompressCloseRunningBody,
     L"关闭窗口会取消当前任务，已完成的视频不受影响。确定关闭吗？"},
    {Str::CompressStatusIdle, L"选择画质后点击“开始压缩”。"},
    {Str::CompressStatusIdleSubtitles, L"添加视频后点击“开始转字幕”。"},
    {Str::CompressStatusIdleBoth, L"点击“开始处理”后先压缩，再自动生成字幕。"},
    {Str::CompressStatusRunning, L"正在压缩 %s/%s"},
    {Str::CompressStatusTranscribing, L"正在生成字幕 %s/%s"},
    {Str::CompressStatusSuspended, L"录制进行中，压缩已暂停；录制结束后会自动继续。"},
    {Str::CompressStatusDone, L"全部完成。"},
    {Str::CompressStatusFailed, L"有 %s 个文件未能完成。"},
    {Str::CompressFileCount, L"%s 个文件"},
    {Str::CompressRemaining, L"约剩余 %s"},
    {Str::CompressFilter, L"视频文件"},
    {Str::ErrTranscodeTitle, L"压缩失败"},
    {Str::ErrTranscodeBody,
     L"这个视频没有压缩完成。请确认源文件可以正常播放，然后重试。"},

    {Str::UpdateMenuCheck, L"检查更新..."},
    {Str::UpdateMenuAvailable, L"发现新版本 %s"},
    {Str::UpdateAvailableTitle, L"发现新版本"},
    {Str::UpdateAvailableBody,
     L"当前版本 %s，最新版本 %s。\n\n是否下载并安装？MeetRec 将退出，替换程序文件后"
     L"自动重新启动。\n\n选择“否”将打开发布页面。"},
    {Str::UpdateLatestTitle, L"已是最新版本"},
    {Str::UpdateLatestBody, L"当前版本 %s 已是最新版本。"},
    {Str::UpdateCheckFailedTitle, L"检查更新失败"},
    {Str::UpdateCheckFailedBody,
     L"无法连接更新服务器或返回数据无效。\n\n%s"},
    {Str::UpdateDownloadTitle, L"软件更新"},
    {Str::UpdateDownloading, L"正在下载 MeetRec %s..."},
    {Str::UpdateVerifying, L"正在校验更新包..."},
    {Str::UpdateReady, L"下载完成，正在重启并安装..."},
    {Str::UpdateFailedTitle, L"更新失败"},
    {Str::UpdateCancelled, L"已取消更新。"},
    {Str::UpdateCancel, L"取消"},
    {Str::UpdateClose, L"关闭"},
    {Str::UpdateInstallNow, L"立即安装"},
    {Str::UpdateProgress, L"%s / %s"},
    {Str::UpdateToastTitle, L"发现新版本"},
    {Str::UpdateToastBody, L"MeetRec %s 已发布，可在“更多”菜单中安装。"},
    {Str::UpdateNotWritableBody,
     L"安装目录不可写，无法自动更新。已为你在浏览器中打开发布页面。"},
    {Str::UpdateWhileRecording,
     L"录制正在进行，无法安装更新。请先结束录制，然后点击“立即安装”。"},
    {Str::SettingsAutoUpdate, L"自动检查更新"},
    {Str::SettingsAutoUpdateNote, L"每天最多检查一次 GitHub Release。"},
    {Str::SettingsTranscript, L"录制时生成本地转录稿"},
    {Str::SettingsTranscriptNoteReady,
     L"模型已就绪：SenseVoiceSmall int8（本地识别）"},
    {Str::SettingsTranscriptNoteMissing, L"未安装语音模型（勾选上方选项可下载）："},
    {Str::SettingsTranscriptModelMissingTitle, L"语音模型未安装"},
    {Str::SettingsTranscriptModelMissingBody,
     L"请先运行 scripts\\fetch-speech-model.ps1 下载模型，或把模型包解压到："},
    {Str::SettingsTranscriptAudioRequired,
     L"请先启用系统声音或麦克风，否则无法生成会议转录稿。"},
    {Str::SettingsLiveCaptions, L"录制时显示实时字幕"},
    {Str::SettingsLiveCaptionsNote, L"句级字幕；识别在本机完成。"},
    {Str::SettingsLiveCaptionsNeedsTranscript,
     L"请先开启「录制时生成本地转录稿」。"},
    {Str::SettingsPostTranscript, L"录制结束后自动生成字幕"},
    {Str::SettingsPostTranscriptNote,
     L"录制完成后在后台生成；开启实时转录时以实时结果为准。"},
    {Str::SettingsPostTranscriptNoModel,
     L"未安装识别模型，录制后不会生成字幕；重新勾选可下载模型。"},
    {Str::ResultSubtitlesQueued, L"字幕生成已排队"},
    {Str::ResultSubtitlesRunning, L"正在后台生成字幕… %s%"},
    {Str::ResultSubtitlesKeepOpen,
     L"字幕生成期间请不要关闭 MeetRec，关闭会中止本次生成。"},
    {Str::ResultSubtitlesDone, L"字幕已生成：%s"},
    {Str::ResultSubtitlesNoSpeech, L"未识别到语音，未生成字幕"},
    {Str::ResultSubtitlesNoModel, L"未安装识别模型，本次未生成字幕"},
    {Str::StartupModelMissingTitle, L"未安装识别模型"},
    {Str::StartupModelMissingBody,
     L"「录制结束后自动生成字幕」已开启，但本机还没有识别模型，录制完成后不会生成字幕。\n\n"
     L"现在下载模型（约 155 MB）吗？选择「否」可以稍后在「设置 → 字幕」里下载，"
     L"或关闭该选项。"},
    {Str::DialogOk, L"确定"},
    {Str::DialogCancel, L"取消"},
    {Str::DialogYes, L"是"},
    {Str::DialogNo, L"否"},
    {Str::ResultSubtitlesFailed, L"字幕生成失败，详情见日志"},
    {Str::TrayCaptions, L"实时字幕"},
    {Str::CaptionButtonLabel, L"字幕"},
    {Str::CaptionTooltipOn, L"开启实时字幕"},
    {Str::CaptionTooltipOff, L"关闭实时字幕"},
    {Str::CaptionTooltipSetup, L"会议转录未开启；点击打开字幕设置"},
    {Str::SettingsCaptionStyle, L"字幕样式"},
    {Str::CaptionFontLabel, L"字体"},
    {Str::CaptionSizeLabel, L"字号"},
    {Str::CaptionColorLabel, L"颜色"},
    {Str::CaptionPositionLabel, L"位置"},
    {Str::CaptionColorAuto, L"自动（按说话人）"},
    {Str::CaptionColorWhite, L"白色"},
    {Str::CaptionColorYellow, L"黄色"},
    {Str::CaptionColorBlue, L"蓝色"},
    {Str::CaptionColorGreen, L"绿色"},
    {Str::CaptionColorOrange, L"橙色"},
    {Str::CaptionPositionBottomCenter, L"底部居中"},
    {Str::CaptionPositionTopCenter, L"顶部居中"},
    {Str::CaptionPositionBottomLeft, L"左下角"},
    {Str::CaptionPositionBottomRight, L"右下角"},
    {Str::CaptionFontYahei, L"微软雅黑"},
    {Str::CaptionFontSegoe, L"Segoe UI"},
    {Str::CaptionFontSimSun, L"宋体"},
    {Str::CaptionFontArial, L"Arial"},
    {Str::ModelDownloadTitle, L"下载会议语音模型"},
    {Str::ModelDownloadHeading, L"正在下载会议语音模型"},
    {Str::ModelDownloadPromptTitle, L"需要下载语音模型"},
    {Str::ModelDownloadPromptBody,
     L"会议转录需要下载语音模型（约 155 MB，解压后约 230 MB）。是否现在下载？"},
    {Str::ModelDownloadPreparing, L"正在准备…"},
    {Str::ModelDownloadStatusModel, L"正在下载模型文件…"},
    {Str::ModelDownloadStatusVerify, L"正在校验文件…"},
    {Str::ModelDownloadStatusVad, L"正在下载语音检测模型…"},
    {Str::ModelDownloadStatusExtract, L"正在解压…"},
    {Str::ModelDownloadStatusInstall, L"正在安装…"},
    {Str::ModelDownloadStatusDone, L"下载完成，模型已安装。"},
    {Str::ModelDownloadStatusFailed, L"下载失败。"},
    {Str::ModelDownloadStatusCancelled, L"已取消下载。"},
    {Str::ModelDownloadStatusCancelling, L"正在取消…"},
    {Str::ModelDownloadBytes, L"%s / %s"},
    {Str::ModelDownloadInstalledTo, L"已安装到 %s"},
    {Str::ModelDownloadCancel, L"取消"},
    {Str::ModelDownloadClose, L"关闭"},
    {Str::ModelDownloadDone, L"完成"},
    {Str::SettingsModelDownload, L"下载"},
    {Str::NavCaptions, L"字幕"},
    {Str::SettingsCaptionsHint, L"会议转录、实时字幕、字幕样式与翻译。字幕浮层右上角的拖动点可调整位置，双击恢复。"},
    {Str::SettingsTranslation, L"实时翻译字幕"},
    {Str::SettingsTranslationLanguage, L"目标语言"},
    {Str::SettingsTranslationNote,
     L"翻译会将识别出的文字发送到 Microsoft 在线服务（Bing）；音频不会上传。"
     L"该免费公共接口可能受网络或服务调整影响。"},
    {Str::SettingsTranslationNeedsCaptions, L"请先开启会议转录和实时字幕。"},
    {Str::TranslationLangEnglish, L"英语"},
    {Str::TranslationLangChinese, L"简体中文"},
    {Str::TranslationLangJapanese, L"日语"},
    {Str::TranslationLangKorean, L"韩语"},
    {Str::TranslationLangFrench, L"法语"},
    {Str::TranslationLangGerman, L"德语"},
    {Str::TranslationLangSpanish, L"西班牙语"},
    {Str::TranslationLangRussian, L"俄语"},

    {Str::NavAi, L"AI 配置"},
    {Str::SettingsAiHint, L"配置 OpenAI 兼容的 AI 服务。API Key 仅加密保存在本机，不会写入日志或诊断包。"},
    {Str::AiProviderLabel, L"AI 供应商"},
    {Str::AiEndpointLabel, L"Endpoint"},
    {Str::AiApiKeyLabel, L"API Key"},
    {Str::AiFetchModels, L"获取模型"},
    {Str::AiFetchingModels, L"正在获取模型列表…"},
    {Str::AiModelsFetched, L"已获取 %s 个模型"},
    {Str::AiModelsFetchFailed, L"获取失败：%s"},
    {Str::AiModelsStale, L"Endpoint 或 API Key 已更改，请重新获取模型列表。"},
    {Str::AiModelsEmpty, L"没有获取到可用模型。"},
    {Str::AiNeedEndpoint, L"请先填写 Endpoint。"},
    {Str::AiNeedKey, L"请先填写 API Key。"},
    {Str::AiSectionModels, L"模型分配"},
    {Str::AiSummaryLabel, L"会议总结"},
    {Str::AiSummaryNone, L"不使用"},
    {Str::AiSummaryNote, L"生成字幕后用该模型输出会议总结（<录制文件名>.summary.md）。"},
    {Str::AiSummaryReady, L"将使用所选模型生成会议总结。"},
    {Str::AiTranslationLabel, L"翻译模型"},
    {Str::AiTranslationBing, L"免费 Bing 翻译（默认）"},
    {Str::AiTranslationNote, L"不选择时继续使用免费 Bing 翻译；选择后实时字幕翻译改用所选模型。"},
    {Str::AiTranslationReady, L"实时字幕翻译将使用所选模型。"},
    {Str::AiSttLabel, L"语音转文字"},
    {Str::AiTtsLabel, L"语音合成"},
    {Str::AiSourceLocal, L"本地"},
    {Str::AiSourceCloud, L"云端"},
    {Str::AiSttLocalReady, L"本地 SenseVoice 模型已就绪。"},
    {Str::AiSttLocalMissing, L"本地语音模型未安装，请在“字幕”页下载模型包或切换到云端。"},
    {Str::AiSttCloudNoModel, L"请选择云端语音转文字模型。"},
    {Str::AiSttCloudReady, L"符合要求：将用于录后字幕（实时字幕仍使用本地模型）。"},
    {Str::AiSttCloudInvalid, L"所选模型不符合语音转文字要求。"},
    {Str::AiTtsLocalReady, L"本地系统语音引擎可用（Windows SAPI）。"},
    {Str::AiTtsLocalMissing, L"未检测到本地语音引擎（Windows SAPI 语音）。"},
    {Str::AiTtsCloudNoModel, L"请选择云端语音模型。"},
    {Str::AiTtsCloudReady, L"符合要求：将用于云端语音合成。"},
    {Str::AiTtsCloudInvalid, L"所选模型不符合语音合成要求。"},
    {Str::AiChatInvalid, L"所选模型不符合要求：不是对话模型。"},
    {Str::AiModelNotFetched, L"尚未获取模型列表，请点击“获取模型”。"},
    {Str::AiNoCompatibleModels, L"模型列表中没有符合该用途的模型。"},
    {Str::AiNotSelected, L"选择模型…"},
    {Str::AiIncompatibleTitle, L"模型不符合要求"},
    {Str::AiIncompatibleBody, L"所选模型「%s」不符合要求：%s"},
    {Str::AiReasonNotChat, L"不是对话模型"},
    {Str::AiReasonNotTranscription, L"不是语音转文字模型（模型名需含 whisper / transcribe / asr 等特征）"},
    {Str::AiReasonNotTts, L"不是语音合成模型（模型名需含 tts / cosyvoice 等特征）"},
    {Str::AiTtsPreview, L"试听"},
    {Str::AiTtsPreviewing, L"正在试听…"},
    {Str::AiTtsPreviewOk, L"试听完成。"},
    {Str::AiTtsPreviewFailed, L"试听失败：%s"},
    {Str::AiTtsSample, L"这是一段语音试听，用于确认语音模型工作正常。"},
    {Str::AiSttLocalMissingTitle, L"本地语音模型未安装"},
    {Str::AiTtsLocalMissingTitle, L"本地语音引擎不可用"},
    {Str::AiCloudConfigInvalidTitle, L"AI 配置不完整"},
    {Str::ResultSummaryQueued, L"会议总结生成已排队"},
    {Str::ResultSummaryRunning, L"正在生成会议总结…"},
    {Str::ResultSummaryDone, L"已生成字幕与会议总结：%s"},
    {Str::ResultSummaryOnlyDone, L"会议总结已保存：%s"},
    {Str::ResultSummaryFailed, L"字幕已生成，但会议总结生成失败"},
    {Str::ResultSummaryOnlyFailed, L"会议总结生成失败，详情见日志"},
    {Str::ResultSubtitlesNoStt, L"语音转文字未就绪，本次未生成字幕"},
    {Str::SettingsPostTranscriptNoStt, L"语音转文字未就绪（本地模型缺失或云端配置不完整），录制后不会生成字幕。"},
    {Str::ToastSummaryTitle, L"会议总结已生成"},
    {Str::ToastSummaryBody, L"字幕与会议总结已保存到录制文件旁。"},
    {Str::ToastSummaryFailedTitle, L"会议总结生成失败"},
    {Str::ToastSummaryFailedBody, L"字幕已保存，但会议总结未能生成，详情见日志。"},
};

constexpr Entry kEn[] = {
    {Str::AppName, L"MeetRec"},
    {Str::AppTagline, L"Window recorder for meetings and demos"},

    {Str::Settings, L"Settings"},
    {Str::More, L"More"},
    {Str::Minimize, L"Minimize"},
    {Str::Maximize, L"Maximize"},
    {Str::Restore, L"Restore"},
    {Str::Close, L"Close"},
    {Str::About, L"About"},
    {Str::Exit, L"Exit"},

    {Str::SectionTarget, L"Choose a window to record"},
    {Str::SectionTargetActive, L"Recording this window"},
    {Str::ChangeWindow, L"Change..."},
    {Str::SectionAudio, L"Audio settings"},
    {Str::AudioHelp, L"How to choose?"},
    {Str::SectionOther, L"Other settings"},
    {Str::RecordSystemAudio, L"System audio (other participants)"},
    {Str::RecordMicrophone, L"Microphone (my voice)"},
    {Str::Quality, L"Quality"},
    {Str::SaveLocation, L"Save to"},
    {Str::Preview, L"Preview"},
    {Str::ShowPreview, L"Show preview"},
    {Str::PreviewHint,
     L"This is a preview of the selected window. Other windows are never recorded."},
    {Str::MinimizeHint,
     L"Tip: don't minimize the target window - Windows may stop redrawing it and the "
     L"recording freezes."},
    {Str::AudioDeviceHint,
     L"Pick the microphone your meeting app is using. Headphones are recommended; "
     L"speakers can cause echo."},
    {Str::AudioNoDevices, L"No audio devices detected. You can still record video."},

    {Str::NoTarget, L"No window selected"},
    {Str::ChooseWindow, L"Choose window"},
    {Str::NoWindows, L"No recordable windows yet. Open your meeting or demo window first."},
    {Str::Rescan, L"Scan again"},
    {Str::TargetUnavailable, L"This window is no longer available. Choose another one."},
    {Str::TargetPickerTitle, L"Choose a window to record"},
    {Str::TargetPickerHint,
     L"Pick the window where your meeting or demo is running. Other windows are never "
     L"included."},
    {Str::TargetPickerSearch, L"Search windows or apps..."},
    {Str::TargetPickerEmpty,
     L"No recordable windows found. Open a meeting or demo window first."},
    {Str::TargetPickerNoMatch, L"No matching windows"},
    {Str::TargetPickerSelect, L"Select this window"},
    {Str::TargetPickerCancel, L"Cancel"},
    {Str::TargetPickerFilter, L"Meeting apps only"},
    {Str::TargetPickerNoMeetingApps,
     L"No meeting-app windows found. Join a meeting, or turn off the filter to see all "
     L"windows."},

    {Str::QualityLow, L"Smooth (720p, 30 FPS)"},
    {Str::QualityStandard, L"Standard (1080p, 30 FPS)"},
    {Str::QualityHigh, L"High (1080p, 60 FPS)"},

    {Str::Ready, L"Ready"},
    {Str::ReadyHint, L"Check the window and audio settings, then start recording."},
    {Str::ReadyNoTargetHint, L"Choose a window to record, then start."},
    {Str::Recording, L"Recording"},
    {Str::Paused, L"Paused"},
    {Str::PausedHint, L"Nothing is recorded while paused. Click Resume to continue."},
    {Str::Preparing, L"Getting ready..."},
    {Str::PreparingHint, L"Preparing the window and encoder. This takes a few seconds."},
    {Str::Saving, L"Saving..."},
    {Str::SavingHint, L"Finishing the file. This can take a few seconds."},
    {Str::StartRecording, L"Start recording"},
    {Str::Pause, L"Pause"},
    {Str::Resume, L"Resume recording"},
    {Str::StopAndSave, L"Stop & save"},
    {Str::MuteMicrophone, L"Mute recording mic"},
    {Str::UnmuteMicrophone, L"Unmute recording mic"},
    {Str::MicMutedHint,
     L"Muted in the recording: your voice is not recorded (meeting unaffected)"},
    {Str::MicSystemMutedHint,
     L"Microphone muted in Windows: your voice is not recorded"},
    {Str::MicUnmutedHint, L"Recording microphone is on: your voice is recorded again"},
    {Str::PreviewOff, L"Preview is off"},
    {Str::PreviewEmpty, L"Select a window to see the preview"},
    {Str::PreviewLoading, L"Preparing the preview..."},
    {Str::PreviewRecordingEmpty, L"The preview appears after recording starts"},
    {Str::PreviewUnavailable, L"This window can't be previewed. Recording is not affected."},
    {Str::DefaultDevicePrefix, L"Default"},
    {Str::DefaultDeviceLabel, L"Default - %s"},
    {Str::SampleRateLabel, L"%s kHz, %s ch"},

    {Str::RecordingComplete, L"Recording complete!"},
    {Str::ResultSavedHint, L"Your recording has been saved."},
    {Str::FileName, L"File name"},
    {Str::Duration, L"Duration"},
    {Str::FileSize, L"Size"},
    {Str::SavedIn, L"Saved to"},
    {Str::OpenFile, L"Open file"},
    {Str::OpenFolder, L"Open folder"},
    {Str::RecordAgain, L"Record again"},
    {Str::StoppedTitle, L"Recording stopped"},
    {Str::StoppedHint, L"Everything recorded so far was saved."},
    {Str::StoppedErrorTitle, L"Recording stopped - file saved"},
    {Str::StoppedErrorHint, L"An error occurred. What was recorded has been saved."},
    {Str::NotSavedHint, L"No recording file was created."},

    {Str::RecordingFailed, L"Recording failed"},
    {Str::StartFailedHint,
     L"Recording couldn't start. Check that the window is still open and the audio "
     L"devices are available."},
    {Str::ErrorCodeLabel, L"Error code"},
    {Str::ErrorDetailLabel, L"Details"},
    {Str::ViewHelp, L"View help"},
    {Str::CreateDiagnostics, L"Create diagnostics..."},
    {Str::Retry, L"Try again"},
    {Str::DiagnosticsCreated, L"Diagnostics package created"},
    {Str::DiagnosticsCreatedBody, L"The package was saved to:\n%s"},
    {Str::DiagnosticsFailed, L"Couldn't create a diagnostics package"},
    {Str::DiagnosticsFailedBody, L"Logs are available at: %s"},
    {Str::HelpTitle, L"Recording help"},
    {Str::HelpBody,
     L"- Don't minimize the target window; its picture may freeze.\n"
     L"- Pick the microphone your meeting app uses in Settings > Devices.\n"
     L"- Headphones are recommended; speakers cause echo.\n"
     L"- You can pause at any time; nothing is recorded while paused.\n"
     L"- When you stop, the file is saved to the folder shown on the main window."},
    {Str::ErrorSavedTitle, L"Recording stopped - file saved"},
    {Str::ErrorSavedHint, L"An error occurred. What was recorded has been saved."},
    {Str::EmptyRecordingHint,
     L"No video frames were recorded; the file may not play. Try another window."},

    {Str::ErrInitOsUnsupportedTitle, L"Windows version not supported"},
    {Str::ErrInitOsUnsupportedBody,
     L"MeetRec requires Windows 10 version 2004 (x64) or later."},
    {Str::ErrInitDriverMissingTitle, L"Recording display unavailable"},
    {Str::ErrInitDriverMissingBody,
     L"Window recording doesn't need a virtual display. Choose the window again and retry."},
    {Str::ErrInitD3dTitle, L"Graphics unavailable"},
    {Str::ErrInitD3dBody, L"Update your graphics driver, then try again."},
    {Str::ErrDisplayNotFoundTitle, L"Recording display not found"},
    {Str::ErrDisplayNotFoundBody, L"Choose the window again and retry."},
    {Str::ErrDisplayDisconnectedTitle, L"Recording display disconnected"},
    {Str::ErrDisplayDisconnectedBody, L"Recording stopped and everything recorded was saved."},
    {Str::ErrTargetInvalidTitle, L"Window unavailable"},
    {Str::ErrTargetInvalidBody,
     L"The selected window was closed or hidden. Choose another window."},
    {Str::ErrTargetLostTitle, L"Window closed"},
    {Str::ErrTargetLostBody,
     L"The window you were recording was closed. Recording stopped and the file was saved."},
    {Str::ErrCaptureInitTitle, L"Screen capture failed"},
    {Str::ErrCaptureInitBody, L"Try another window, or restart MeetRec."},
    {Str::ErrDeviceLostTitle, L"Graphics device reset"},
    {Str::ErrDeviceLostBody,
     L"Recording stopped and the file was saved. If this keeps happening, update your "
     L"graphics driver."},
    {Str::ErrEncoderUnavailableTitle, L"No video encoder available"},
    {Str::ErrEncoderUnavailableBody,
     L"Update your graphics driver, or switch the encoder to software in Settings, then "
     L"try again."},
    {Str::ErrWriteFailedTitle, L"Encoder stopped responding"},
    {Str::ErrWriteFailedBody, L"Recording stopped safely and the file was kept."},
    {Str::ErrOutputNotWritableTitle, L"Save folder not writable"},
    {Str::ErrOutputNotWritableBody, L"Choose a folder where your account can write files."},
    {Str::ErrDiskLowTitle, L"Not enough disk space"},
    {Str::ErrDiskLowBody, L"Free up space or choose another save location, then try again."},
    {Str::ErrFinalizeTitle, L"Couldn't finalize the file"},
    {Str::ErrFinalizeBody, L"The recording couldn't be finished; the partial file was kept."},
    {Str::ErrInternalTitle, L"Command unavailable"},
    {Str::ErrInternalBody,
     L"Try again in a moment. If it persists, create a diagnostics package."},

    {Str::SettingsTitle, L"Settings"},
    {Str::NavGeneral, L"General"},
    {Str::NavAudio, L"Audio"},
    {Str::NavRecording, L"Recording"},
    {Str::NavAbout, L"About"},
    {Str::SaveLocationLabel, L"Save location"},
    {Str::FileNameFormat, L"File name format"},
    {Str::FileNameFormatNote, L"Generated automatically from the recording start time."},
    {Str::AfterRecording, L"After recording"},
    {Str::ShowCompletionNotification, L"Show a completion notification"},
    {Str::AutoOpenOutputFolder, L"Open the folder when finished"},
    {Str::MinimizeToTray, L"Minimize to the system tray"},
    {Str::MinimizeToTrayNote, L"Closing the recorder window keeps recording in the background."},
    {Str::InterfaceLanguage, L"Language"},
    {Str::SettingsTheme, L"Theme"},
    {Str::ThemeSystem, L"Follow system"},
    {Str::ThemeLight, L"Light"},
    {Str::ThemeDark, L"Dark"},
    {Str::LanguageSystem, L"Use system language"},
    {Str::LanguageChinese, L"中文（简体）"},
    {Str::LanguageEnglish, L"English"},
    {Str::AudioSettingsHint,
     L"Choose the audio sources new recordings start with. Meeting apps may use their "
     L"own device selection."},
    {Str::AudioSystemDefault, L"Record system audio by default"},
    {Str::AudioMicDefault, L"Record the microphone by default"},
    {Str::RecordingSettingsHint,
     L"Pick the video quality and encoder. Automatic uses x264 for maximum compatibility; "
     L"Hardware uses the GPU to lower CPU usage and the same constant-quality recipe as the "
     L"compressor, so file sizes stay close."},
    {Str::Encoder, L"Encoder"},
    {Str::EncoderAuto, L"Automatic (recommended)"},
    {Str::EncoderHardware, L"Hardware (GPU)"},
    {Str::EncoderSoftware, L"Software (most compatible)"},
    {Str::CaptureCursor, L"Capture the mouse cursor"},
    {Str::PreviewDefault, L"Show the preview by default"},
    {Str::AboutVersion, L"Version"},
    {Str::AboutBuild, L"Build"},
    {Str::AboutMadeFor,
     L"Window recorder for meetings and demos. Everything stays on this PC."},
    {Str::AboutAuthor, L"Author"},
    {Str::AboutDiagnostics, L"Create diagnostics..."},
    {Str::AboutLogs, L"Open logs folder"},
    {Str::AboutLicense, L"Open source under GPL-3.0. Records locally. Nothing is uploaded."},
    {Str::SettingsSaved, L"Settings saved"},
    {Str::BrowseEllipsis, L"Browse..."},
    {Str::Apply, L"Apply"},

    {Str::TrayOpen, L"Show main window"},
    {Str::TrayStop, L"Stop recording"},
    {Str::TrayPause, L"Pause recording"},
    {Str::TrayResume, L"Resume recording"},
    {Str::TraySettings, L"Settings..."},
    {Str::TrayHelp, L"Help..."},
    {Str::TrayExit, L"Exit"},
    {Str::TrayRecordingElapsed, L"Recording %s"},
    {Str::TrayPausedElapsed, L"Paused %s"},
    {Str::TrayReady, L"MeetRec - Ready"},
    {Str::TrayError, L"MeetRec - Error"},
    {Str::TrayRecordingTooltip, L"MeetRec - Recording %s"},
    {Str::TrayPausedTooltip, L"MeetRec - Paused %s"},
    {Str::TrayErrorTooltip, L"MeetRec - Recording error"},
    {Str::ToastRecordingTitle, L"Recording"},
    {Str::ToastSavedTitle, L"Recording saved"},
    {Str::ToastPausedTitle, L"Paused"},
    {Str::ToastMicMutedTitle, L"Recording microphone muted"},
    {Str::ToastMicUnmutedTitle, L"Recording microphone on"},
    {Str::ToastSubtitlesTitle, L"Subtitles ready"},
    {Str::ToastSubtitlesBody, L"Saved next to the recording."},
    {Str::ToastSubtitlesNoSpeechTitle, L"No speech recognized"},
    {Str::ToastSubtitlesNoSpeechBody, L"No recognizable speech was found."},
    {Str::ToastSubtitlesFailedTitle, L"Subtitle generation failed"},
    {Str::ToastSubtitlesFailedBody, L"See the log for details."},
    {Str::ToastInfoClose, L"Dismiss notification"},

    {Str::ConfirmCloseRecordingTitle, L"Recording in progress"},
    {Str::ConfirmCloseRecordingBody,
     L"Stop recording and close the window? The file will be saved first."},
    {Str::ConfirmExitRecordingTitle, L"Exit MeetRec"},
    {Str::ConfirmExitRecordingBody,
     L"Recording is in progress. Stop recording, save the file, and exit? The recording "
     L"cannot continue after you exit."},
    {Str::ConfirmExitPreparingBody,
     L"Recording is getting ready. Exiting cancels this recording. Continue?"},
    {Str::NoTargetPrompt, L"Choose a window"},
    {Str::NoTargetPromptBody, L"Select the window you want to record first."},
    {Str::CannotStartTitle, L"Can't start recording"},
    {Str::DeviceHintTitle, L"Choose the audio devices your meeting uses"},
    {Str::DeviceHintBody,
     L"Meeting apps (Teams, Zoom, Tencent Meeting, and others) may pick their own\n"
     L"devices, which can differ from the Windows default.\n\n"
     L"Open the meeting app's Settings > Devices page to see which microphone it uses,\n"
     L"then select the same device in MeetRec. Headphones avoid echo.\n"
     L"Ctrl+Alt+M during recording mutes only the recorded mic; the meeting app\n"
     L"still hears you."},
    {Str::PathInvalidTitle, L"Save location unavailable"},
    {Str::PathInvalidBody, L"Choose a folder that exists and that you can write to."},
    {Str::SavingCloseBlocked, L"Saving the recording. Please wait."},
    {Str::ConfirmClosePostTranscriptTitle, L"Subtitles are being generated"},
    {Str::ConfirmClosePostTranscriptBody,
     L"Subtitles are still being generated in the background. Closing MeetRec now "
     L"cancels this subtitle job.\n"
     L"The saved recording is not affected.\n\nClose anyway?"},

    {Str::BrowseForFolder, L"Choose a folder"},
    {Str::NotAvailable, L"-"},
    {Str::Loading, L"Loading..."},
    {Str::Ellipsis, L"..."},

    {Str::CompressMenu, L"Compress videos..."},
    {Str::CompressTitle, L"Compress videos"},
    {Str::CompressAdd, L"Add videos..."},
    {Str::CompressClear, L"Clear list"},
    {Str::CompressEmptyTitle, L"No videos yet"},
    {Str::CompressEmptyHint,
     L"Drop older recordings here, or click Add videos. Output is H.264 MP4 and the "
     L"original files are never modified."},
    {Str::CompressEmptyHintSubtitles,
     L"Drop the videos you want to transcribe here, or click Add videos. Subtitles are "
     L"saved next to each video as .srt / .txt."},
    {Str::CompressQuality, L"Quality"},
    {Str::CompressQualityLow, L"Light"},
    {Str::CompressQualityStandard, L"Standard"},
    {Str::CompressQualityHigh, L"High"},
    {Str::CompressTask, L"Task"},
    {Str::CompressTaskCompress, L"Compress videos only"},
    {Str::CompressTaskSubtitles, L"Subtitles only"},
    {Str::CompressTaskBoth, L"Compress + subtitles"},
    {Str::CompressTaskHintSubtitles,
     L"Subtitles are written next to each video (.srt / .txt); recognition runs on this PC."},
    {Str::CompressTaskHintBoth,
     L"Compress first, then generate subtitles for the compressed video."},
    {Str::CompressResolution, L"Resolution"},
    {Str::CompressResKeep, L"Keep source resolution"},
    {Str::CompressRes720, L"720p (smaller)"},
    {Str::CompressRes1080, L"1080p"},
    {Str::CompressHardware, L"Hardware acceleration"},
    {Str::CompressHardwareHint,
     L"Hardware acceleration is on: faster, but output files may be larger."},
    {Str::CompressOutput, L"Output folder"},
    {Str::CompressOutputSame, L"Same folder as the source"},
    {Str::CompressOutputChoose, L"Change..."},
    {Str::CompressOutputReset, L"Reset"},
    {Str::CompressChooseFolder, L"Choose output folder"},
    {Str::CompressStart, L"Start compressing"},
    {Str::CompressStartSubtitles, L"Start subtitles"},
    {Str::CompressStartBoth, L"Start processing"},
    {Str::CompressResume, L"Resume"},
    {Str::CompressCancel, L"Cancel current"},
    {Str::CompressQueued, L"Queued"},
    {Str::CompressProbing, L"Reading..."},
    {Str::CompressRunning, L"Compressing %s"},
    {Str::CompressDone, L"Done"},
    {Str::CompressFailedLabel, L"Failed"},
    {Str::CompressSubtitlesQueued, L"Subtitles queued"},
    {Str::CompressSubtitlesRunning, L"Subtitles %s%"},
    {Str::CompressSubtitlesDone, L"Subtitles ready"},
    {Str::CompressSubtitlesNoSpeech, L"No speech recognized"},
    {Str::CompressSubtitlesFailed, L"Subtitle generation failed"},
    {Str::CompressNoModel,
     L"The speech model is not installed, so subtitles are unavailable. Download it in "
     L"Settings > Captions."},
    {Str::CompressOpenFile, L"Open file"},
    {Str::CompressOpenFolder, L"Open folder"},
    {Str::CompressSizeChange, L"%s → %s"},
    {Str::CompressRemove, L"Remove"},
    {Str::CompressEstimate, L"Estimated output up to %s"},
    {Str::CompressTotalEstimate, L"%s files - estimated output up to %s"},
    {Str::CompressSmallSource, L"The source bitrate is already low; gains may be limited."},
    {Str::CompressProbeFailed, L"Could not read this file's details; you can still try."},
    {Str::CompressNoFfmpeg,
     L"ffmpeg.exe is missing, so compression is unavailable. Keep it next to MeetRec.exe."},
    {Str::CompressRecordingHint, L"Recording is in progress; compression is unavailable."},
    {Str::CompressCloseRunningTitle, L"Compression in progress"},
    {Str::CompressCloseRunningBody,
     L"Closing cancels the current job. Finished videos are kept. Close anyway?"},
    {Str::CompressStatusIdle, L"Choose a quality and click Start compressing."},
    {Str::CompressStatusIdleSubtitles, L"Add videos, then click Start subtitles."},
    {Str::CompressStatusIdleBoth,
     L"Click Start processing to compress first, then generate subtitles automatically."},
    {Str::CompressStatusRunning, L"Compressing %s/%s"},
    {Str::CompressStatusTranscribing, L"Generating subtitles %s/%s"},
    {Str::CompressStatusSuspended,
     L"Paused while recording; compression resumes automatically afterwards."},
    {Str::CompressStatusDone, L"All done."},
    {Str::CompressStatusFailed, L"%s files could not be completed."},
    {Str::CompressFileCount, L"%s files"},
    {Str::CompressRemaining, L"About %s left"},
    {Str::CompressFilter, L"Video files"},
    {Str::ErrTranscodeTitle, L"Compression failed"},
    {Str::ErrTranscodeBody,
     L"This video was not compressed. Check that the source plays correctly, then retry."},

    {Str::UpdateMenuCheck, L"Check for updates..."},
    {Str::UpdateMenuAvailable, L"Version %s available"},
    {Str::UpdateAvailableTitle, L"Update available"},
    {Str::UpdateAvailableBody,
     L"You have %s; the latest version is %s.\n\nDownload and install now? MeetRec will "
     L"exit, replace the program files, and restart automatically.\n\nChoose No to open "
     L"the release page instead."},
    {Str::UpdateLatestTitle, L"Up to date"},
    {Str::UpdateLatestBody, L"MeetRec %s is the latest version."},
    {Str::UpdateCheckFailedTitle, L"Update check failed"},
    {Str::UpdateCheckFailedBody,
     L"Could not contact the update server, or the response was invalid.\n\n%s"},
    {Str::UpdateDownloadTitle, L"Software update"},
    {Str::UpdateDownloading, L"Downloading MeetRec %s..."},
    {Str::UpdateVerifying, L"Verifying the update package..."},
    {Str::UpdateReady, L"Download complete. Restarting to install..."},
    {Str::UpdateFailedTitle, L"Update failed"},
    {Str::UpdateCancelled, L"Update cancelled."},
    {Str::UpdateCancel, L"Cancel"},
    {Str::UpdateClose, L"Close"},
    {Str::UpdateInstallNow, L"Install now"},
    {Str::UpdateProgress, L"%s / %s"},
    {Str::UpdateToastTitle, L"Update available"},
    {Str::UpdateToastBody, L"MeetRec %s is available; install it from the More menu."},
    {Str::UpdateNotWritableBody,
     L"The install folder is not writable, so MeetRec cannot update itself. The release "
     L"page has been opened in your browser."},
    {Str::UpdateWhileRecording,
     L"Recording is in progress. Finish the recording first, then click Install now."},
    {Str::SettingsAutoUpdate, L"Check for updates automatically"},
    {Str::SettingsAutoUpdateNote, L"Checks GitHub Releases at most once a day."},
    {Str::SettingsTranscript, L"Save a meeting transcript while recording"},
    {Str::SettingsTranscriptNoteReady, L"Model ready: SenseVoiceSmall int8 (local)"},
    {Str::SettingsTranscriptNoteMissing, L"Speech model not installed (enable the option above to download):"},
    {Str::SettingsTranscriptModelMissingTitle, L"Speech model not installed"},
    {Str::SettingsTranscriptModelMissingBody,
     L"Run scripts\\fetch-speech-model.ps1 to download the model, or extract the pack to:"},
    {Str::SettingsTranscriptAudioRequired,
     L"Enable system audio or the microphone first — a transcript needs at least one "
     L"source."},
    {Str::SettingsLiveCaptions, L"Show live captions while recording"},
    {Str::SettingsLiveCaptionsNote,
     L"Sentence-level captions; recognition stays on this PC."},
    {Str::SettingsLiveCaptionsNeedsTranscript,
     L"Enable a meeting transcript first."},
    {Str::SettingsPostTranscript, L"Generate subtitles after recording"},
    {Str::SettingsPostTranscriptNote,
     L"Background job; the live transcript wins when both are on."},
    {Str::SettingsPostTranscriptNoModel,
     L"The speech model is not installed, so no subtitles will be written; re-check the box to download it."},
    {Str::ResultSubtitlesQueued, L"Subtitles queued"},
    {Str::ResultSubtitlesRunning, L"Generating subtitles… %s%"},
    {Str::ResultSubtitlesKeepOpen,
     L"Keep MeetRec open while subtitles are generated; closing cancels the job."},
    {Str::ResultSubtitlesDone, L"Subtitles ready: %s"},
    {Str::ResultSubtitlesNoSpeech, L"No speech recognized; no subtitles written"},
    {Str::ResultSubtitlesNoModel,
     L"The speech model is not installed; no subtitles were written"},
    {Str::StartupModelMissingTitle, L"Speech model not installed"},
    {Str::StartupModelMissingBody,
     L"\"Generate subtitles after recording\" is on, but the speech model is not "
     L"installed on this PC, so recordings will not get subtitles.\n\n"
     L"Download the model now (about 155 MB)? Choose No to download it later in "
     L"Settings -> Captions, or to turn the option off."},
    {Str::DialogOk, L"OK"},
    {Str::DialogCancel, L"Cancel"},
    {Str::DialogYes, L"Yes"},
    {Str::DialogNo, L"No"},
    {Str::ResultSubtitlesFailed, L"Subtitle generation failed; see the log"},
    {Str::TrayCaptions, L"Live captions"},
    {Str::CaptionButtonLabel, L"CC"},
    {Str::CaptionTooltipOn, L"Turn on live captions"},
    {Str::CaptionTooltipOff, L"Turn off live captions"},
    {Str::CaptionTooltipSetup,
     L"Meeting transcript is off; click to open caption settings"},
    {Str::SettingsCaptionStyle, L"Caption style"},
    {Str::CaptionFontLabel, L"Font"},
    {Str::CaptionSizeLabel, L"Size"},
    {Str::CaptionColorLabel, L"Color"},
    {Str::CaptionPositionLabel, L"Position"},
    {Str::CaptionColorAuto, L"Auto (by speaker)"},
    {Str::CaptionColorWhite, L"White"},
    {Str::CaptionColorYellow, L"Yellow"},
    {Str::CaptionColorBlue, L"Blue"},
    {Str::CaptionColorGreen, L"Green"},
    {Str::CaptionColorOrange, L"Orange"},
    {Str::CaptionPositionBottomCenter, L"Bottom center"},
    {Str::CaptionPositionTopCenter, L"Top center"},
    {Str::CaptionPositionBottomLeft, L"Bottom left"},
    {Str::CaptionPositionBottomRight, L"Bottom right"},
    {Str::CaptionFontYahei, L"Microsoft YaHei UI"},
    {Str::CaptionFontSegoe, L"Segoe UI"},
    {Str::CaptionFontSimSun, L"SimSun"},
    {Str::CaptionFontArial, L"Arial"},
    {Str::ModelDownloadTitle, L"Download speech model"},
    {Str::ModelDownloadHeading, L"Downloading the speech model"},
    {Str::ModelDownloadPromptTitle, L"Speech model required"},
    {Str::ModelDownloadPromptBody,
     L"Meeting transcription needs a speech model (~155 MB download, ~230 MB "
     L"installed). Download it now?"},
    {Str::ModelDownloadPreparing, L"Preparing…"},
    {Str::ModelDownloadStatusModel, L"Downloading the model file…"},
    {Str::ModelDownloadStatusVerify, L"Verifying the file…"},
    {Str::ModelDownloadStatusVad, L"Downloading the voice activity model…"},
    {Str::ModelDownloadStatusExtract, L"Extracting…"},
    {Str::ModelDownloadStatusInstall, L"Installing…"},
    {Str::ModelDownloadStatusDone, L"Download complete; the model is installed."},
    {Str::ModelDownloadStatusFailed, L"Download failed."},
    {Str::ModelDownloadStatusCancelled, L"Download cancelled."},
    {Str::ModelDownloadStatusCancelling, L"Cancelling…"},
    {Str::ModelDownloadBytes, L"%s / %s"},
    {Str::ModelDownloadInstalledTo, L"Installed to %s"},
    {Str::ModelDownloadCancel, L"Cancel"},
    {Str::ModelDownloadClose, L"Close"},
    {Str::ModelDownloadDone, L"Done"},
    {Str::SettingsModelDownload, L"Download"},
    {Str::NavCaptions, L"Captions"},
    {Str::SettingsCaptionsHint,
     L"Meeting transcript, live captions, caption style and translation. "
     L"Drag the grip in the overlay's top-right corner to move it; double-click "
     L"to reset."},
    {Str::SettingsTranslation, L"Translate live captions"},
    {Str::SettingsTranslationLanguage, L"Target language"},
    {Str::SettingsTranslationNote,
     L"Translation sends the recognized text to Microsoft's online service (Bing); "
     L"audio is never uploaded. This free public endpoint may be affected by network "
     L"or service changes."},
    {Str::SettingsTranslationNeedsCaptions,
     L"Enable the meeting transcript and live captions first."},
    {Str::TranslationLangEnglish, L"English"},
    {Str::TranslationLangChinese, L"Simplified Chinese"},
    {Str::TranslationLangJapanese, L"Japanese"},
    {Str::TranslationLangKorean, L"Korean"},
    {Str::TranslationLangFrench, L"French"},
    {Str::TranslationLangGerman, L"German"},
    {Str::TranslationLangSpanish, L"Spanish"},
    {Str::TranslationLangRussian, L"Russian"},

    {Str::NavAi, L"AI"},
    {Str::SettingsAiHint, L"Configure an OpenAI-compatible AI service. The API key is encrypted on this PC and never written to logs or diagnostics."},
    {Str::AiProviderLabel, L"AI provider"},
    {Str::AiEndpointLabel, L"Endpoint"},
    {Str::AiApiKeyLabel, L"API Key"},
    {Str::AiFetchModels, L"Fetch models"},
    {Str::AiFetchingModels, L"Fetching model list…"},
    {Str::AiModelsFetched, L"Fetched %s models"},
    {Str::AiModelsFetchFailed, L"Fetch failed: %s"},
    {Str::AiModelsStale, L"Endpoint or API key changed; fetch the model list again."},
    {Str::AiModelsEmpty, L"No models were returned."},
    {Str::AiNeedEndpoint, L"Enter an endpoint first."},
    {Str::AiNeedKey, L"Enter an API key first."},
    {Str::AiSectionModels, L"Model roles"},
    {Str::AiSummaryLabel, L"Meeting summary"},
    {Str::AiSummaryNone, L"Not used"},
    {Str::AiSummaryNote, L"After the subtitles, this model writes a meeting summary (<recording>.summary.md)."},
    {Str::AiSummaryReady, L"The selected model will write meeting summaries."},
    {Str::AiTranslationLabel, L"Translation"},
    {Str::AiTranslationBing, L"Free Bing translation (default)"},
    {Str::AiTranslationNote, L"When empty, free Bing translation stays in use; otherwise live captions are translated by the selected model."},
    {Str::AiTranslationReady, L"Live captions will be translated by the selected model."},
    {Str::AiSttLabel, L"Speech to text"},
    {Str::AiTtsLabel, L"Text to speech"},
    {Str::AiSourceLocal, L"Local"},
    {Str::AiSourceCloud, L"Cloud"},
    {Str::AiSttLocalReady, L"Local SenseVoice model is ready."},
    {Str::AiSttLocalMissing, L"The local speech model isn't installed. Download it on the Captions page or switch to Cloud."},
    {Str::AiSttCloudNoModel, L"Choose a cloud speech-to-text model."},
    {Str::AiSttCloudReady, L"Compatible: used for post-recording subtitles (live captions stay local)."},
    {Str::AiSttCloudInvalid, L"The selected model does not meet the speech-to-text requirement."},
    {Str::AiTtsLocalReady, L"Local speech engine available (Windows SAPI)."},
    {Str::AiTtsLocalMissing, L"No local speech engine (Windows SAPI voice) was found."},
    {Str::AiTtsCloudNoModel, L"Choose a cloud text-to-speech model."},
    {Str::AiTtsCloudReady, L"Compatible: used for cloud text-to-speech."},
    {Str::AiTtsCloudInvalid, L"The selected model does not meet the text-to-speech requirement."},
    {Str::AiChatInvalid, L"The selected model is not suitable: not a chat model."},
    {Str::AiModelNotFetched, L"No model list yet. Click Fetch models."},
    {Str::AiNoCompatibleModels, L"No model in the list fits this role."},
    {Str::AiNotSelected, L"Choose a model…"},
    {Str::AiIncompatibleTitle, L"Incompatible model"},
    {Str::AiIncompatibleBody, L"The selected model \"%s\" is not suitable: %s"},
    {Str::AiReasonNotChat, L"not a chat model"},
    {Str::AiReasonNotTranscription, L"not a speech-to-text model (name needs whisper / transcribe / asr markers)"},
    {Str::AiReasonNotTts, L"not a text-to-speech model (name needs tts / cosyvoice markers)"},
    {Str::AiTtsPreview, L"Preview"},
    {Str::AiTtsPreviewing, L"Playing preview…"},
    {Str::AiTtsPreviewOk, L"Preview played."},
    {Str::AiTtsPreviewFailed, L"Preview failed: %s"},
    {Str::AiTtsSample, L"This is a voice preview to confirm the speech model works."},
    {Str::AiSttLocalMissingTitle, L"Local speech model missing"},
    {Str::AiTtsLocalMissingTitle, L"Local speech engine unavailable"},
    {Str::AiCloudConfigInvalidTitle, L"AI configuration incomplete"},
    {Str::ResultSummaryQueued, L"Meeting summary queued"},
    {Str::ResultSummaryRunning, L"Generating meeting summary…"},
    {Str::ResultSummaryDone, L"Subtitles and summary saved: %s"},
    {Str::ResultSummaryOnlyDone, L"Meeting summary saved: %s"},
    {Str::ResultSummaryFailed, L"Subtitles saved, but the summary failed"},
    {Str::ResultSummaryOnlyFailed, L"Meeting summary failed; see the log"},
    {Str::ResultSubtitlesNoStt, L"Speech-to-text is not ready; no subtitles were written"},
    {Str::SettingsPostTranscriptNoStt, L"Speech-to-text is not ready (local model missing or cloud configuration incomplete), so no subtitles will be written."},
    {Str::ToastSummaryTitle, L"Meeting summary ready"},
    {Str::ToastSummaryBody, L"Subtitles and summary were saved next to the recording."},
    {Str::ToastSummaryFailedTitle, L"Meeting summary failed"},
    {Str::ToastSummaryFailedBody, L"Subtitles were saved, but the summary could not be generated; see the log."},
};

constexpr size_t kStrCount = static_cast<size_t>(Str::Count);
std::array<const wchar_t*, kStrCount> g_zh{};
std::array<const wchar_t*, kStrCount> g_en{};
Language g_language = Language::ZhCn;

void LoadTables() {
    static bool loaded = false;
    if (loaded) return;
    for (const Entry& entry : kZh) {
        g_zh[static_cast<size_t>(entry.id)] = entry.text;
    }
    for (const Entry& entry : kEn) {
        g_en[static_cast<size_t>(entry.id)] = entry.text;
    }
    loaded = true;
}

} // namespace

void SetLanguage(Language language) {
    LoadTables();
    g_language = language;
}

Language CurrentLanguage() {
    return g_language;
}

Language DetectSystemLanguage() {
    const LANGID lang = GetUserDefaultUILanguage();
    return PRIMARYLANGID(lang) == LANG_CHINESE ? Language::ZhCn : Language::EnUs;
}

Language LanguageFromSetting(const std::string& value) {
    if (value == "zh-CN") return Language::ZhCn;
    if (value == "en-US") return Language::EnUs;
    return DetectSystemLanguage();
}

const char* LanguageToSetting(Language language) {
    return language == Language::ZhCn ? "zh-CN" : "en-US";
}

const wchar_t* LanguageName(Language language) {
    return language == Language::ZhCn ? Text(Str::LanguageChinese) : Text(Str::LanguageEnglish);
}

const wchar_t* Text(Str id) {
    LoadTables();
    const size_t index = static_cast<size_t>(id);
    const std::array<const wchar_t*, kStrCount>& table =
        g_language == Language::ZhCn ? g_zh : g_en;
    if (index < kStrCount && table[index] != nullptr) return table[index];
    if (index < kStrCount && g_en[index] != nullptr) return g_en[index];
    return L"";
}

std::wstring Format(Str id, const std::vector<std::wstring>& args) {
    const std::wstring pattern = Text(id);
    std::wstring result;
    result.reserve(pattern.size() + 32);
    size_t argIndex = 0;
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == L'%' && i + 1 < pattern.size() && pattern[i + 1] == L's') {
            if (argIndex < args.size()) result += args[argIndex++];
            ++i;
        } else {
            result.push_back(pattern[i]);
        }
    }
    return result;
}

const wchar_t* ErrorTitle(ErrorCode code) {
    switch (code) {
        case ErrorCode::InitOsUnsupported: return Text(Str::ErrInitOsUnsupportedTitle);
        case ErrorCode::InitDriverMissing: return Text(Str::ErrInitDriverMissingTitle);
        case ErrorCode::InitD3dFailed: return Text(Str::ErrInitD3dTitle);
        case ErrorCode::DisplayNotFound: return Text(Str::ErrDisplayNotFoundTitle);
        case ErrorCode::DisplayDisconnected: return Text(Str::ErrDisplayDisconnectedTitle);
        case ErrorCode::TargetInvalid: return Text(Str::ErrTargetInvalidTitle);
        case ErrorCode::TargetLost: return Text(Str::ErrTargetLostTitle);
        case ErrorCode::CaptureInitFailed: return Text(Str::ErrCaptureInitTitle);
        case ErrorCode::CaptureDeviceLost: return Text(Str::ErrDeviceLostTitle);
        case ErrorCode::EncoderUnavailable: return Text(Str::ErrEncoderUnavailableTitle);
        case ErrorCode::EncoderWriteFailed: return Text(Str::ErrWriteFailedTitle);
        case ErrorCode::OutputNotWritable: return Text(Str::ErrOutputNotWritableTitle);
        case ErrorCode::OutputDiskLow: return Text(Str::ErrDiskLowTitle);
        case ErrorCode::FinalizeFailed: return Text(Str::ErrFinalizeTitle);
        case ErrorCode::TranscodeFailed: return Text(Str::ErrTranscodeTitle);
        case ErrorCode::InternalState: return Text(Str::ErrInternalTitle);
        case ErrorCode::None: return Text(Str::RecordingFailed);
    }
    return Text(Str::RecordingFailed);
}

const wchar_t* ErrorMessage(ErrorCode code) {
    switch (code) {
        case ErrorCode::InitOsUnsupported: return Text(Str::ErrInitOsUnsupportedBody);
        case ErrorCode::InitDriverMissing: return Text(Str::ErrInitDriverMissingBody);
        case ErrorCode::InitD3dFailed: return Text(Str::ErrInitD3dBody);
        case ErrorCode::DisplayNotFound: return Text(Str::ErrDisplayNotFoundBody);
        case ErrorCode::DisplayDisconnected: return Text(Str::ErrDisplayDisconnectedBody);
        case ErrorCode::TargetInvalid: return Text(Str::ErrTargetInvalidBody);
        case ErrorCode::TargetLost: return Text(Str::ErrTargetLostBody);
        case ErrorCode::CaptureInitFailed: return Text(Str::ErrCaptureInitBody);
        case ErrorCode::CaptureDeviceLost: return Text(Str::ErrDeviceLostBody);
        case ErrorCode::EncoderUnavailable: return Text(Str::ErrEncoderUnavailableBody);
        case ErrorCode::EncoderWriteFailed: return Text(Str::ErrWriteFailedBody);
        case ErrorCode::OutputNotWritable: return Text(Str::ErrOutputNotWritableBody);
        case ErrorCode::OutputDiskLow: return Text(Str::ErrDiskLowBody);
        case ErrorCode::FinalizeFailed: return Text(Str::ErrFinalizeBody);
        case ErrorCode::TranscodeFailed: return Text(Str::ErrTranscodeBody);
        case ErrorCode::InternalState: return Text(Str::ErrInternalBody);
        case ErrorCode::None: return Text(Str::StartFailedHint);
    }
    return Text(Str::StartFailedHint);
}

bool ErrorStoppedRecording(ErrorCode code) {
    switch (code) {
        case ErrorCode::DisplayDisconnected:
        case ErrorCode::TargetLost:
        case ErrorCode::CaptureDeviceLost:
        case ErrorCode::EncoderWriteFailed:
        case ErrorCode::OutputNotWritable:
        case ErrorCode::OutputDiskLow:
        case ErrorCode::FinalizeFailed:
            return true;
        default:
            return false;
    }
}

std::wstring FormatDuration(std::int64_t milliseconds) {
    if (milliseconds < 0) milliseconds = 0;
    const std::int64_t totalSeconds = milliseconds / 1000;
    wchar_t buffer[32] = {};
    swprintf_s(buffer, L"%02lld:%02lld:%02lld", totalSeconds / 3600,
               (totalSeconds / 60) % 60, totalSeconds % 60);
    return buffer;
}

std::wstring FormatBytes(std::uint64_t bytes) {
    wchar_t buffer[64] = {};
    if (bytes < 1024) {
        swprintf_s(buffer, L"%llu B", static_cast<unsigned long long>(bytes));
    } else if (bytes < 1024ull * 1024ull) {
        swprintf_s(buffer, L"%.1f KB", static_cast<double>(bytes) / 1024.0);
    } else if (bytes < 1024ull * 1024ull * 1024ull) {
        const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
        if (mb >= 100.0) swprintf_s(buffer, L"%.0f MB", mb);
        else swprintf_s(buffer, L"%.1f MB", mb);
    } else {
        const double gb = static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0);
        swprintf_s(buffer, L"%.2f GB", gb);
    }
    return buffer;
}

} // namespace vsr::app::i18n
