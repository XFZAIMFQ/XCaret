# XCaret 开发指南

[返回首页](../README.zh-CN.md) · [English](development.md)

## 构建与测试

需要 64 位 C++20 工具链、CMake 3.23 或更高版本及 Ninja。debug 和 release 预设支持 MSVC 与 CLion 自带的 MinGW。首次配置会从 NuGet 下载固定版本的 WebView2 SDK 并校验 SHA-256。

以下 PowerShell 脚本需要 Visual Studio C++ Build Tools 和 Windows SDK。请在项目根目录运行。

~~~powershell
# 编译并测试，不覆盖 dist 中的程序
./scripts/build.ps1 -Config debug -SkipCopy

# 编译、测试并生成安装包及便携包
./scripts/package.ps1
~~~

打包前请先退出从 `dist` 运行的程序。脚本会从 PATH 或 CLion 查找 CMake 和 Ninja，也可以向构建脚本传入 `-CLionHome`。打包脚本会将校验过的 Inno Setup 编译器下载到 `build`，在 `dist` 下生成安装包、便携包和 `SHA256SUMS.txt`。

## 版本和自动构建

[CMakeLists.txt](../CMakeLists.txt) 中的版本号用于 Windows 文件信息、关于窗口和包名。配置 debug 预设后，可运行 `cmake --build --preset debug --target version` 查看版本与构建 ID。本地默认使用配置时的 UTC 时间戳，也可以在配置前设置 `XCARET_BUILD_ID`。

手动运行 [GitHub Actions 工作流](../.github/workflows/build.yml) 时，工作流会构建、测试并上传构建产物，不会发布新版本。构建 ID 由 GitHub 运行 ID 和尝试次数组成。

推送与 CMake 版本一致的标签（如 `v0.3.0`）即可触发发布。测试和校验通过后，工作流会创建 GitHub Release，自动生成更新说明，并附上安装包、便携压缩包和 `SHA256SUMS.txt`。已有的 Release 会保持原样。

## 诊断

Java 编辑器需要启用 Java 辅助功能。可通过 `XCARET_JAVA_HOME` 或 `JAVA_HOME` 指定包含 Java Access Bridge 的运行时。

~~~powershell
./build/msvc/debug/xcaret_probe.exe --watch 200
./build/msvc/debug/xcaret_probe.exe --java 200
./build/msvc/debug/xcaret_probe.exe --edit 60
~~~

运行上面的 Debug 构建脚本后即可使用探针。前两条命令采样前台窗口。最后一条会创建临时输入框并移动光标。

要分析滚动、点击和方向键移动，请在项目根目录运行以下命令。

~~~powershell
./build/msvc/debug/xcaret_probe.exe --details 750 > ./build/caret.log
~~~

每轮查询后等待约 40 ms。可在次数后追加一个或多个前台进程 PID 来限制输出范围。默认覆盖所有前台程序，只记录鼠标按下、滚轮和方向键按下，不记录输入文本或窗口标题。分享前可检查日志中的进程名和屏幕坐标。

- `INPUT #n` 记录操作，`SAMPLE after=#n` 对应采样开始前最近处理的操作。一次采样间隔内可发生多次操作。无变化时约每半秒输出一次。
- `caret` 是探针选取的光标左上角，`marker` 是实际浮标的顶部中心。坐标单位为屏幕像素。`dx/dy` 是相同焦点下与上一轮有效坐标的差值，缺失时为 `-`。
- `Win32`、`MSAA` 和 Java 窗口的 `JAB` 供交叉比较。`viewport` 表示 Java 编辑区的可见边界，`-` 表示未获取到。`PROVIDER` 在窗口或辅助功能信息变化时输出。进程名不可读时以窗口类名代替。
