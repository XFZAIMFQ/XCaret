<div align="center">
  <img src="docs/logo-concepts/svg/D-corner.svg" width="72" height="72" alt="XCaret Logo" />
  <h1>XCaret</h1>
  <p>
    <strong>适用于 Windows 11 的输入法状态提示工具。</strong><br />
    在文本插入光标旁，随时看清中文、英文和大写锁定状态。
  </p>
  <p>
    <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-blue.svg" alt="License: MIT" /></a>
    <img src="https://img.shields.io/badge/Platform-Windows%2011%20x64-18181b" alt="Windows 11 x64" />
    <img src="https://img.shields.io/badge/Stack-C%2B%2B20-41b883" alt="C++20" />
    <img src="https://img.shields.io/badge/UI-WebView2-0078D4" alt="WebView2" />
  </p>
  <p>
    <a href="README.md">English</a> | <strong>简体中文</strong>
  </p>
</div>

---

## 功能特性

- **光标跟随**　标记跟随文本插入光标移动。支持的编辑器和浏览器无需安装扩展，也无需管理员权限。
- **分状态设置**　为中文、英文和大写锁定分别选择颜色、形状、自定义图标或符号。
- **实时预览**　在深色或浅色编辑区试打，调整标记大小、间距和位置。
- **显示时机**　可选始终显示、仅中文时显示，或切换后显示一秒。
- **便携配置**　将设置和图案保存在同一个 INI 文件中，方便备份和迁移。

| 默认标记 | 输入状态 |
| --- | --- |
| 青色实心圆 | 中文 |
| 灰色空心圆 | 英文 |
| 橙色三角形 | 大写锁定 |

## 快速开始

从 [GitHub Releases](https://github.com/XFZAIMFQ/XCaret/releases) 下载安装包或便携压缩包。安装时需要管理员授权，并会为所有用户创建开始菜单快捷方式。默认安装到系统的 64 位程序目录，通常为 `C:\Program Files\XCaret`。要安装到 D 盘，只需在安装目录页把盘符 `C` 改为 `D`。便携版解压后运行 `XCaret.exe`。

单击托盘图标或再次运行程序即可打开设置。点击预览区上方的中文、英文或大写，分别修改对应的样式。大小、间距、位置和显示时机由三个状态共用。点击「关于 XCaret」查看版本和构建 ID。

关闭设置后程序仍在托盘运行。右键托盘图标可以暂停、仅显示中文标记、查看诊断或退出。登录启动默认关闭。移动便携版前，请先关闭已开启的登录启动项。

如果已安装到 `%LOCALAPPDATA%\Programs`，建议先退出并卸载旧版，避免重复安装。安装到 Program Files 后，建议将配置保存在 AppData。

### 自定义标记

选择输入状态，点击形状行末尾的 **＋**，输入符号或选择图片，再点击「应用」。支持 PNG、ICO、SVG、JPEG、WebP、GIF 和 BMP，文件最大 5 MB。程序将图案处理为 48 × 48 的静态图像，保留透明背景并嵌入配置。原文件移动后仍能使用。点击自定义缩略图可以更换图案。

### 配置管理

点击设置底部的「配置管理」选择保存位置。切换时会用当前设置覆盖目标位置的旧配置。若要保留两套设置，请先导出备份。

| 保存位置 | 自动保存路径 |
| --- | --- |
| AppData（默认） | `%LOCALAPPDATA%\XCaret\settings.ini` |
| 程序所在目录 | 与 `XCaret.exe` 同目录的 `XCaret.ini`，需要目录写入权限 |

启动时优先读取程序旁的 `XCaret.ini`。切回 AppData 后，原文件会重命名为 `XCaret.ini.bak`。「导出配置」可另存一个包含自定义图案的 INI 文件。恢复时，先退出 XCaret，再将备份按上表的文件名复制到使用中的位置。登录启动项和 WebView2 缓存单独管理。

设置窗口按需加载 Microsoft Edge WebView2 Runtime。浮标独立运行。

## 兼容性

- **Windows Terminal 和串口调试助手（SerialDebug）** 可能将键盘焦点交给零尺寸或隐藏的 WinUI 输入窗口。XCaret 使用前台窗口内获得焦点的文本区域校验光标坐标。
  如果串口助手的空输入框报告光标处于活动状态却没有提供坐标，XCaret 会根据输入框边界和显示缩放比例估算首字符位置。
- **STM32CubeMX** 的 Java 对话框在高缩放屏幕上可能仍报告 96 DPI。XCaret 按所在显示器的缩放比例和原点换算光标位置。
- **微信电脑版（Weixin.exe）** 的聊天输入框为空时，可能没有系统光标坐标。当前台 Qt 窗口没有提供文本光标时，XCaret 会在窗口下部检测闪烁的竖线，首次识别可能需要约一秒。像素只在本机内存中短暂处理，不识别文字、不保存图片、不上传。近期确认过的位置在竖线再次出现时可直接识别。光标不闪烁或被遮挡时，这种方法可能失效。
- **Windows 搜索** 可能遮挡普通浮标。XCaret 会优先把标记放在面板外侧，通常沿面板上边缘水平跟随光标。此时面板边界优先于设置中的标记方向。

程序先读取 Win32 系统光标，再尝试 MSAA、UI Automation 或 Java Access Bridge。已识别的密码框、未知输入状态或无法定位时会隐藏标记。诊断信息包括进程号、输入法状态码和坐标，不记录键入内容。

已在手心输入法、Windows 标准编辑框、VS Code、Chrome 和 CLion 2026.3 上测试免插件路径。测试 CLion 时已启用 Java 辅助功能。程序不会自行更改这些设置。可以通过 `XCARET_JAVA_HOME` 或 `JAVA_HOME` 指定兼容的 Java 运行时。其他输入法、自绘编辑器和远程桌面仍需逐一验证。标记可能遮挡周围文字或候选框。

## 开发与构建

使用 CLion 或安装了 CMake Tools 的 VS Code 打开项目。需要 64 位 C++20 工具链、CMake 3.23 或更高版本及 Ninja。debug 和 release 预设支持 MSVC 与 CLion 自带的 MinGW。首次配置会从 NuGet 下载固定版本的 WebView2 SDK 并校验 SHA-256。

发布构建需要 Visual Studio C++ Build Tools 和 Windows SDK。在项目根目录运行 PowerShell。

~~~powershell
# 编译并测试，不覆盖 dist 中的程序
./scripts/build.ps1 -Config debug -SkipCopy

# 编译、测试并生成安装包及便携包
./scripts/package.ps1
~~~

打包前请先退出从 `dist` 运行的程序。脚本会从 PATH 或 CLion 查找 CMake 和 Ninja，也可以向构建脚本传入 `-CLionHome`。打包脚本会将校验过的 Inno Setup 编译器下载到 `build`，在 `dist` 下生成安装包、便携包和 `SHA256SUMS.txt`。

### 版本和自动构建

[CMakeLists.txt](CMakeLists.txt) 中的版本号用于 Windows 文件信息、关于窗口和包名。配置 debug 预设后，可运行 `cmake --build --preset debug --target version` 查看版本与构建 ID。本地默认使用配置时的 UTC 时间戳，也可以在配置前设置 `XCARET_BUILD_ID`。

手动运行 [GitHub Actions 工作流](.github/workflows/build.yml) 时，工作流会构建、测试并上传构建产物，不会发布新版本。构建 ID 由 GitHub 运行 ID 和尝试次数组成。

推送与 CMake 版本一致的标签（如 `v0.3.0`）即可触发发布。测试和校验通过后，工作流会创建 GitHub Release，自动生成更新说明，并附上安装包、便携压缩包和 `SHA256SUMS.txt`。已有的 Release 会保持原样。

### 目录结构

| 目录 | 用途 |
| --- | --- |
| `src/app` | 程序生命周期、托盘菜单、事件 |
| `src/tracking` | 光标定位与输入状态检测 |
| `src/overlay` | 支持 DPI 缩放的浮标窗口 |
| `src/settings` | 配置读写、WebView2 宿主和 `ui/` 页面 |
| `src/resources` | 程序图标与 Windows 资源模板 |
| `cmake`、`scripts`、`packaging` | 工程配置、自动构建与安装包 |
| `tests` | 自动测试和桌面诊断工具 |

C++ 代码使用 clang-format，网页资源使用 Prettier。[六款设计稿](docs/logo-concepts/svg/index.html) 均保留。程序图标来自 [D-corner.svg](docs/logo-concepts/svg/D-corner.svg)。按 [icon.cjs](scripts/icon.cjs) 首行安装依赖后，运行 `node scripts/icon.cjs` 可重新生成图标。

### 诊断

~~~powershell
./build/msvc/release/xcaret_probe.exe --watch 200
./build/msvc/release/xcaret_probe.exe --java 200
./build/msvc/release/xcaret_probe.exe --edit 60
~~~

前两条命令采样前台窗口。最后一条会创建临时输入框并移动光标。

## 开源协议

[MIT](LICENSE) © 2026 XCaret Contributors。第三方组件保留各自的许可证。
