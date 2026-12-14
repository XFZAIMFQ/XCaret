# XCaret development guide

[Back to README](../README.md) · [简体中文](development.zh-CN.md)

## Build and test

Use a 64-bit C++20 toolchain, CMake 3.23 or later and Ninja. The debug and release presets work with MSVC or CLion's bundled MinGW. The first configuration downloads the pinned WebView2 SDK from NuGet and checks its SHA-256 digest.

To use the PowerShell scripts, install Visual Studio C++ Build Tools and the Windows SDK. In PowerShell, run the following commands from the repository root.

~~~powershell
# Compile and test without replacing the executable in dist
./scripts/build.ps1 -Config debug -SkipCopy

# Build and test Release, then create the installer and portable ZIP
./scripts/package.ps1
~~~

Quit any running copy from `dist` before packaging. The scripts find CMake and Ninja on PATH or in CLion. Pass `-CLionHome` to the build script for a custom installation. Packaging downloads a checksum-pinned Inno Setup compiler into `build`. Outputs in `dist` include the installer, portable ZIP and `SHA256SUMS.txt`.

## Versioning and CI

The project version in [CMakeLists.txt](../CMakeLists.txt) feeds Windows file metadata, the About dialog and package names. Run `cmake --build --preset debug --target version` after configuring the debug preset to print the version and build ID. Local builds use a UTC configuration timestamp. Set `XCARET_BUILD_ID` before configuration to override it.

Run [the workflow](../.github/workflows/build.yml) manually to build, test and upload workflow artifacts without publishing. CI uses the GitHub run ID and attempt number as the build ID.

To publish, push a tag matching the CMake version, such as `v0.3.0`. After tests and checksum verification pass, the workflow creates a GitHub Release with generated notes, the installer, the portable ZIP and `SHA256SUMS.txt`. Existing releases are left unchanged.

## Diagnostics

For Java editors, enable Java accessibility and point `XCARET_JAVA_HOME` or `JAVA_HOME` to a runtime with Java Access Bridge.

~~~powershell
./build/msvc/debug/xcaret_probe.exe --watch 200
./build/msvc/debug/xcaret_probe.exe --java 200
./build/msvc/debug/xcaret_probe.exe --edit 60
~~~

The Debug build script produces the probe. The first two commands sample the foreground window. The last opens a temporary edit control and moves its caret automatically.

For a timeline of scrolling, clicks and arrow keys, run the following from the project root after running the Debug build script.

~~~powershell
./build/msvc/debug/xcaret_probe.exe --details 750 > ./build/caret.log
~~~

The probe waits about 40 ms between queries. Append foreground process IDs after the count to restrict output. By default it reports mouse button presses, wheel events and arrow presses across foreground apps. It omits typed text and window titles. Review process names and screen coordinates before sharing.

- `INPUT #n` identifies an action. `after=#n` identifies the latest action processed before sampling. Several inputs may precede one sample. Unchanged samples appear roughly every half second.
- `caret` is the selected caret's top left and `marker` is the overlay's top center in screen pixels. `dx/dy` compare consecutive valid samples with the same focus. A dash means unavailable.
- Compare `Win32`, `MSAA` and, for Java windows, `JAB`. For Java editors, `viewport` shows the visible bounds or `-` when unavailable. The probe prints `PROVIDER` when window or accessibility details change. It falls back to the window class if the executable name is unavailable.
