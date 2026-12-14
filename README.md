<div align="center">
  <img src="docs/logo-concepts/svg/D-corner.svg" width="72" height="72" alt="XCaret Logo" />
  <h1>XCaret</h1>
  <p>
    <strong>Input mode indicators for Windows 11.</strong><br />
    See Chinese, English and Caps Lock status right where you type.
  </p>
  <p>
    <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-blue.svg" alt="License: MIT" /></a>
    <img src="https://img.shields.io/badge/Platform-Windows%2011%20x64-18181b" alt="Windows 11 x64" />
    <img src="https://img.shields.io/badge/Stack-C%2B%2B20-41b883" alt="C++20" />
    <img src="https://img.shields.io/badge/UI-WebView2-0078D4" alt="WebView2" />
  </p>
  <p>
    <strong>English</strong> | <a href="README.zh-CN.md">简体中文</a>
  </p>
</div>

---

## Features

- **Caret tracking** — The marker follows the insertion point without editor or browser extensions.
- **Custom markers** — Pick a color and shape for each input mode, or use your own image or symbol.
- **Live preview** — Type on a light or dark background while adjusting the marker’s size, position and spacing.
- **Visibility** — Show the marker all the time, only in Chinese mode or for one second after switching modes.
- **Portable settings** — Back up your preferences and custom artwork in a single INI file.

| Input mode | Default marker |
| --- | --- |
| Chinese | ● Teal dot |
| English | ○ Gray ring |
| Caps Lock | ▲ Amber triangle |

## Getting started

Download XCaret for Windows 11 x64 from [GitHub Releases](https://github.com/XFZAIMFQ/XCaret/releases).

- **Installer** — Run the installer and approve the administrator prompt. Launch XCaret from the Start menu.
- **Portable ZIP** — Extract the archive and run `XCaret.exe`. No administrator privileges are required.

Click the system tray icon to open settings. XCaret follows the Windows display language by default. Use the language menu at the top to switch between English and Simplified Chinese. To launch XCaret automatically, enable **Start XCaret at sign-in**.

XCaret keeps running when you close the settings window. Right-click the tray icon to pause the marker, show it only in Chinese mode, view the last detection result or quit.

### Custom markers

1. Select Chinese, English or Caps Lock above the preview.
2. Choose a color and shape. To use a symbol or image, click **+** at the end of the shape row, enter a symbol or select a file, then click **Apply**.
3. Type in the preview. If the marker covers text or the IME candidate window, adjust its position and spacing. Size and placement apply to all three modes.

XCaret accepts PNG, ICO, SVG, JPEG, WebP, GIF and BMP files up to 5 MB. The artwork is embedded in your settings, so you can move or delete the original file.

### Configuration

Open **Configuration** at the bottom of settings to export a backup or change the save location. For a portable setup, choose the application directory to keep your settings with the executable.

| Location | Configuration file |
| --- | --- |
| AppData (default) | `%LOCALAPPDATA%\XCaret\settings.ini` |
| Application directory (requires write access) | `XCaret.ini` next to `XCaret.exe` |

**Switching locations overwrites the destination file.** Back it up first if you want to keep it. To restore a backup, quit XCaret and copy the file to the appropriate location using the filename above. If both files exist, XCaret loads `XCaret.ini`.

## Troubleshooting

### Why is the marker missing in some text fields?

Check the tray menu to make sure the marker isn’t paused, then set visibility to **Always**. If the problem affects a specific app, place the caret in the affected field, right-click the tray icon and select **Last detection result**.

XCaret hides the marker in recognized password fields and when it can’t determine the caret position or input mode.

### Why doesn’t the marker follow the caret in JetBrains IDEs?

Check that Java Access Bridge is enabled. XCaret looks for a Java runtime in `XCARET_JAVA_HOME` and `JAVA_HOME`. To select a specific runtime, set `XCARET_JAVA_HOME` to the directory containing `bin\windowsaccessbridge-64.dll` and restart XCaret.

### Why won’t the settings window open?

If the tray icon is visible but settings won’t open, check that Microsoft Edge WebView2 Runtime is installed.

## Development

You’ll need a 64-bit C++20 compiler, CMake 3.23 or later and Ninja. The `debug` and `release` CMake presets support MSVC and MinGW.

Run these commands from the repository root to build and test the Debug version.

~~~powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
~~~

Launch `build\debug\XCaret.exe` to try the build. To create an installer and portable ZIP, install Visual Studio C++ Build Tools and the Windows SDK, then run `./scripts/package.ps1`. Both packages appear in `dist`.

See the [development guide](docs/development.md) for the release workflow and caret diagnostics.

## License

[MIT](LICENSE) © 2026 XCaret Contributors. Third-party components retain their own licenses.
