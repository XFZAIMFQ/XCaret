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

- **Caret tracking** follows the insertion point in supported editors and browsers without extensions or administrator privileges.
- **Per-mode markers** let you choose a color and shape for Chinese, English and Caps Lock independently. Use an image, icon or typed symbol for a custom marker.
- **Live preview** shows how the size, gap and position look against light and dark backgrounds.
- **Display rules** keep the marker visible, show it only in Chinese mode or hide it one second after a mode change.
- **Portable settings** keep your markers and preferences together in a single INI file.

| Default marker | Input mode |
| --- | --- |
| Teal dot | Chinese |
| Gray ring | English |
| Amber triangle | Caps Lock |

## Getting started

Download the installer or portable ZIP from [GitHub Releases](https://github.com/XFZAIMFQ/XCaret/releases). The installer requires administrator approval and creates a Start menu shortcut for all users. The default destination is `C:\Program Files\XCaret` on a typical system. To install on another drive, change just the drive letter on the destination page. For the portable build, extract the ZIP and run `XCaret.exe`.

Click the tray icon or launch XCaret again to open settings. Select a mode above the preview to change its shape and color. Size, gap, position and visibility apply to all three modes. The preview lets you type sample text locally. **About XCaret** shows the version and build ID.

Closing settings leaves the marker running. Right-click the tray icon to pause, show only Chinese mode, inspect diagnostics or quit. Start at sign-in is optional and off by default. Disable it before moving a portable copy.

If you previously installed XCaret under `%LOCALAPPDATA%\Programs`, exit and uninstall that copy first to avoid duplicate installations. Keep settings in AppData when installing under Program Files.

### Custom markers

Choose a mode and click **+** in the shape row. Enter a symbol or select a PNG, ICO, SVG, JPEG, WebP, GIF or BMP file up to 5 MB. Click **Apply**. XCaret stores a static 48 × 48 transparent image in the configuration. You can move the original file afterwards. Click the custom thumbnail to replace it.

### Configuration

Open **Configuration management** at the bottom of settings. Switching locations copies the current configuration over the destination. Export a backup first if you want to keep both versions.

| Location | Automatic save path |
| --- | --- |
| AppData (default) | `%LOCALAPPDATA%\XCaret\settings.ini` |
| Application directory | `XCaret.ini` next to `XCaret.exe` in a writable directory |

At startup, the adjacent `XCaret.ini` takes priority. Switching back to AppData renames it to `XCaret.ini.bak`. **Export** writes a separate INI including custom artwork. To restore, quit XCaret and copy the backup to the active path using the correct filename. The Windows sign-in entry and WebView2 cache are separate.

The settings window loads the embedded UI on demand using Microsoft Edge WebView2 Runtime. The marker works independently of the settings window.

## Compatibility

- **Windows Terminal and SerialDebug** can route keyboard focus through a zero-sized or hidden WinUI input site. XCaret validates the caret against the focused text area inside the foreground window.
  When SerialDebug reports an active caret in an empty edit box without coordinates, XCaret estimates the first character position from the field bounds and display scale.
- **STM32CubeMX** can report 96 DPI for a Java dialog on a scaled display. XCaret uses the display scale and origin to position the marker.
- **WeChat for Windows (Weixin.exe)** can omit caret coordinates in an empty chat box. When the focused Qt window exposes no text caret, XCaret checks the lower part of that window for a blinking vertical stroke. The first detection can take about a second. Pixel samples are processed in memory and discarded, with no OCR, saved images or uploads. A recently confirmed position can be recognized again as soon as the stroke reappears. This fallback requires a visible, blinking caret.
- **Windows Search** can cover floating windows. XCaret follows the caret horizontally just outside the search panel, normally above its top edge. The panel edge takes priority over the preferred marker side.

XCaret checks the Win32 caret first, then tries accessibility APIs including MSAA, UI Automation and Java Access Bridge. It hides the marker for recognized password fields, unknown input modes and missing caret coordinates. Diagnostics include process IDs, input mode codes and coordinates, without recording typed text.

The native path has been tested with PalmInput, standard Windows edit controls, VS Code, Chrome and CLion 2026.3. The CLion test machine had Java accessibility enabled. XCaret does not change those settings. For Java Access Bridge, set `XCARET_JAVA_HOME` or `JAVA_HOME` to a compatible runtime. Other IMEs, custom editors and remote desktops may behave differently. The marker can overlap nearby text or the IME candidate window.

## Development

Open the project in CLion or VS Code with CMake Tools. Use a 64-bit C++20 toolchain, CMake 3.23 or later and Ninja. The debug and release presets work with MSVC or CLion's bundled MinGW. The first configuration downloads the pinned WebView2 SDK from NuGet and checks its SHA-256 digest.

For production builds, install Visual Studio C++ Build Tools and the Windows SDK. In PowerShell, run the following commands from the repository root.

~~~powershell
# Compile and test without replacing the executable in dist
./scripts/build.ps1 -Config debug -SkipCopy

# Build and test Release, then create the installer and portable ZIP
./scripts/package.ps1
~~~

Quit any running copy from `dist` before packaging. The scripts find CMake and Ninja on PATH or in CLion. Pass `-CLionHome` to the build script for a custom installation. Packaging downloads a checksum-pinned Inno Setup compiler into `build`. Outputs in `dist` include the installer, portable ZIP and `SHA256SUMS.txt`.

### Versioning and CI

The project version in [CMakeLists.txt](CMakeLists.txt) feeds Windows file metadata, the About dialog and package names. Run `cmake --build --preset debug --target version` after configuring the debug preset to print the version and build ID. Local builds use a UTC configuration timestamp. Set `XCARET_BUILD_ID` before configuration to override it.

Run [the workflow](.github/workflows/build.yml) manually to build, test and upload workflow artifacts without publishing. CI uses the GitHub run ID and attempt number as the build ID.

To publish, push a tag matching the CMake version, such as `v0.3.0`. After tests and checksum verification pass, the workflow creates a GitHub Release with generated notes, the installer, the portable ZIP and `SHA256SUMS.txt`. Existing releases are left unchanged.

### Source layout

| Directory | Responsibility |
| --- | --- |
| `src/app` | Process lifecycle, tray menu and events |
| `src/tracking` | Caret discovery and input mode detection |
| `src/overlay` | DPI-aware layered marker window |
| `src/settings` | Preferences, WebView2 host and embedded UI under `ui/` |
| `src/resources` | Application icon and Windows resource template |
| `cmake`, `scripts`, `packaging` | Configuration, build automation and installer |
| `tests` | Automated tests and a desktop diagnostic probe |

Use clang-format for C++ and Prettier for the web assets. The icon is generated from [D-corner.svg](docs/logo-concepts/svg/D-corner.svg). All [six concepts](docs/logo-concepts/svg/index.html) are retained. To regenerate the ICO, install the dependency listed in [icon.cjs](scripts/icon.cjs) and run `node scripts/icon.cjs`.

### Diagnostics

~~~powershell
./build/msvc/release/xcaret_probe.exe --watch 200
./build/msvc/release/xcaret_probe.exe --java 200
./build/msvc/release/xcaret_probe.exe --edit 60
~~~

The first two commands sample the foreground window. The last opens a temporary edit control and moves its caret automatically.

## License

[MIT](LICENSE) © 2026 XCaret Contributors. Third-party components retain their own licenses.
