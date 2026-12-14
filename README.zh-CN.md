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

- **光标跟随**　标记随输入光标移动，无需为编辑器或浏览器安装扩展。
- **自定义样式**　为中文、英文和大写锁定分别设置颜色和形状，也可以用图片或符号作为标记。
- **实时预览**　在深色或浅色背景下试打，调整标记的大小、位置和间距。
- **显示时机**　可选「始终显示」「仅中文时显示」或「切换后显示 1 秒」。
- **便携配置**　设置和自定义图案保存在同一个 INI 文件中，方便备份和迁移。

| 输入状态 | 默认标记 |
| --- | --- |
| 中文 | ● 青色实心圆 |
| 英文 | ○ 灰色空心圆 |
| 大写锁定 | ▲ 橙色三角形 |

## 快速开始

从 [GitHub Releases](https://github.com/XFZAIMFQ/XCaret/releases) 下载适用于 Windows 11 x64 的版本。

- **安装版**　运行安装程序，按提示授权。安装后可从开始菜单启动 XCaret。
- **便携版**　解压 ZIP 文件，直接运行 `XCaret.exe`，无需管理员权限。

单击系统托盘中的 XCaret 图标打开设置。界面默认跟随 Windows 显示语言，也可以在窗口顶部切换简体中文和 English。要随 Windows 自动启动，请勾选「登录时启动 XCaret」。

关闭设置窗口后，XCaret 会继续在后台运行。右键单击托盘图标可暂停显示、切换「仅中文时显示」、查看上次检测结果或退出程序。

### 自定义标记

1. 在预览区上方选择「中文」「英文」或「大写」。
2. 选择颜色和形状，或点击形状栏末尾的 **＋**，输入符号或选择图片，再点击「应用」。
3. 在预览区试打。若标记遮挡了文字或候选框，可在「大小与位置」中调整方向和间距。三种状态共用这些设置。

支持 PNG、ICO、SVG、JPEG、WebP、GIF 和 BMP，文件大小不超过 5 MB。图案会随配置保存，移动或删除原图不影响使用。

### 配置管理

在设置底部打开「配置管理」，可以导出配置或更改保存位置。如果希望配置随便携版一起迁移，选择「程序所在目录」即可。

| 保存位置 | 配置文件 |
| --- | --- |
| AppData（默认） | `%LOCALAPPDATA%\XCaret\settings.ini` |
| 程序所在目录（需有写入权限） | 与 `XCaret.exe` 同目录的 `XCaret.ini` |

**切换保存位置会覆盖目标目录中的旧配置。** 如需保留，请先备份。恢复配置时，先退出 XCaret，再将备份按上表中的文件名放回对应目录。若两处都有配置，程序优先读取 `XCaret.ini`。

## 常见问题

### 为什么有些输入框不显示标记？

确认托盘菜单中没有暂停显示，并将「显示时机」设为「始终显示」。如果问题只出现在某个应用中，先点击该输入框，再从托盘右键菜单中选择「上次检测结果」。

XCaret 会在识别到密码框、无法定位光标或无法判断输入状态时隐藏标记。

### JetBrains IDE 中的标记不跟随光标怎么办？

检查是否已启用 Java Access Bridge，并确认 `XCARET_JAVA_HOME` 或 `JAVA_HOME` 指向的运行时目录下有 `bin\windowsaccessbridge-64.dll`。更改环境变量后，请重启 XCaret。

### 设置窗口打不开怎么办？

设置界面需要 Microsoft Edge WebView2 Runtime。若托盘图标正常显示但无法打开设置，请检查该运行时是否已安装。

## 开发与构建

需要支持 C++20 的 64 位编译器、CMake 3.23 或更高版本和 Ninja。项目提供 `debug` 和 `release` 两个 CMake 预设，支持 MSVC 和 MinGW。

在项目根目录中运行以下命令，编译并测试 Debug 版本。

~~~powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
~~~

编译完成后，运行 `build\debug\XCaret.exe`。如需生成安装包和便携包，请安装 Visual Studio C++ Build Tools 和 Windows SDK，再运行 `./scripts/package.ps1`。生成的文件位于 `dist` 目录。

[开发指南](docs/development.zh-CN.md) 包含发布流程和光标诊断工具的使用方法。

## 开源协议

[MIT](LICENSE) © 2026 XCaret Contributors。第三方组件保留各自的许可证。
