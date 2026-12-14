#include "tracking/automation.h"
#include "overlay/marker.h"
#include "settings/settings_window.h"
#include <shellapi.h>
#include <objbase.h>
#include <array>
#include <commdlg.h>

namespace {
using namespace xc;
constexpr UINT trayEvent = WM_APP + 1;
constexpr UINT refresh = WM_APP + 2;
constexpr UINT timerId = 1;
constexpr UINT saveTimer = 2;
constexpr UINT exportConfig = WM_APP + 4;
constexpr UINT showSettings = WM_APP + 3;
const UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
HWND host{};
bool queued{};
bool focusChanged{};

void CALLBACK onEvent(HWINEVENTHOOK, DWORD event, HWND window, LONG object, LONG, DWORD, DWORD) {
    if (event == EVENT_OBJECT_LOCATIONCHANGE && object != OBJID_CARET)
        return;
    if (event == EVENT_OBJECT_FOCUS || event == EVENT_SYSTEM_FOREGROUND)
        focusChanged = true;
    if (!window || queued)
        return;
    queued = PostMessageW(host, refresh, 0, 0) != FALSE;
}

HICON trayIcon() {
    return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON,
                                         GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
}

struct App {
    Marker marker;
    Automation automation;
    NOTIFYICONDATAW tray{sizeof(tray)};
    Target target;
    Reading reading;
    unsigned epoch{};
    const std::filesystem::path data = dataDirectory();
    ConfigPaths paths = configPaths();
    bool portable = paths.usesPortable();
    const std::filesystem::path& config() const {
        return portable ? paths.portable : paths.appData;
    }
    Preferences prefs = loadPreferences(config());
    std::optional<Preferences> undo;
    SettingsWindow settings;
    Visibility visibility;
    bool pending{};
    std::string status = "ready";
    ULONGLONG lastMode{}, lastLookup{}, lastUpdate{}, lastTip{};
    std::wstring diagnostic;
    UINT interval{};
    std::array<HWINEVENTHOOK, 3> hooks{};

    const wchar_t* tr(const wchar_t* zh, const wchar_t* en) const {
        return chineseUI(prefs.language) ? zh : en;
    }
    App() {
        tray.hWnd = host;
        tray.uID = 1;
        tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        tray.uCallbackMessage = trayEvent;
        tray.hIcon = trayIcon();
        wcscpy_s(tray.szTip, L"XCaret");
        Shell_NotifyIconW(NIM_ADD, &tray);
        if (!prefs.enabled)
            tip(tr(L"已暂停", L"Paused"));
        size_t i = 0;
        for (DWORD event : {EVENT_SYSTEM_FOREGROUND, EVENT_OBJECT_FOCUS, EVENT_OBJECT_LOCATIONCHANGE})
            hooks[i++] = SetWinEventHook(event, event, nullptr, onEvent, 0, 0,
                                         WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    }
    ~App() {
        flush();
        for (auto hook : hooks)
            if (hook)
                UnhookWinEvent(hook);
        KillTimer(host, timerId);
        Shell_NotifyIconW(NIM_DELETE, &tray);
        DestroyIcon(tray.hIcon);
    }
    void syncSettings() {
        settings.sync(prefs, status, undo.has_value(), portable);
    }
    void flush() {
        KillTimer(host, saveTimer);
        if (!pending)
            return;
        pending = !savePreferences(config(), prefs);
        status = pending ? "saveError" : "saved";
        syncSettings();
    }
    void exportPreferences() {
        if (!settings.handle())
            return;
        flush();
        wchar_t file[32768] = L"XCaret-backup.ini";
        OPENFILENAMEW dialog{sizeof(dialog)};
        dialog.hwndOwner = settings.handle();
        dialog.lpstrFile = file;
        dialog.nMaxFile = 32768;
        dialog.lpstrTitle = tr(L"导出 XCaret 配置", L"Export XCaret settings");
        dialog.lpstrDefExt = L"ini";
        dialog.lpstrFilter = tr(L"XCaret 配置 (*.ini)\0*.ini\0", L"XCaret settings (*.ini)\0*.ini\0");
        dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetSaveFileNameW(&dialog)) {
            if (!CommDlgExtendedError())
                return;
            status = "exportError";
        } else {
            status = paths.exportTo(file, prefs);
        }
        syncSettings();
    }
    void change(std::string_view message) {
        if (message == "export") {
            // Modal common dialogs must run outside the WebView2 callback.
            PostMessageW(host, exportConfig, 0, 0);
            return;
        }
        if (message == "portable=0" || message == "portable=1") {
            const bool next = message == "portable=1";
            if (next != portable && paths.switchTo(next, prefs)) {
                portable = next;
                pending = false;
                KillTimer(host, saveTimer);
                status = "moved";
            } else if (next != portable)
                status = "locationError";
            return syncSettings();
        }
        if (message == "ready")
            return syncSettings();
        if (message == "startup=0" || message == "startup=1") {
            bool ok = setStartsAtLogin(message == "startup=1");
            settings.sync(prefs, ok ? "saved" : "startupError", undo.has_value(), portable);
            return;
        }
        auto before = prefs;
        if (message == "reset") {
            undo = prefs;
            prefs = Preferences{};
            prefs.theme = before.theme;
            prefs.language = before.language;
            prefs.lightEditor = before.lightEditor;
            prefs.enabled = before.enabled;
        } else if (message == "undo" && undo) {
            prefs = *undo;
            undo.reset();
        } else {
            if (!prefs.set(message))
                return settings.sync(prefs, "invalid", undo.has_value(), portable);
            undo.reset();
        }
        if (before.enabled != prefs.enabled || before.when != prefs.when)
            visibility = {};
        invalidate();
        tip(prefs.enabled ? tr(L"运行中", L"Running") : tr(L"已暂停", L"Paused"));
        pending = true;
        status = "saving";
        if (!SetTimer(host, saveTimer, 250, nullptr))
            flush();
        if (message == "reset" || message == "undo" || before.language != prefs.language)
            syncSettings();
        update();
    }
    void openSettings() {
        settings.open(data, chineseUI(prefs.language), [this](auto message) { change(message); });
    }
    void setInterval(UINT ms) {
        if (interval != ms) {
            SetTimer(host, timerId, ms, nullptr);
            interval = ms;
        }
    }
    void invalidate() {
        ++epoch;
        marker.hide();
        target = {};
        lastMode = lastLookup = lastUpdate = lastTip = 0;
    }
    void tip(const std::wstring& text) {
        auto newTip = L"XCaret  " + text;
        if (newTip != tray.szTip) {
            wcsncpy_s(tray.szTip, newTip.c_str(), _TRUNCATE);
            Shell_NotifyIconW(NIM_MODIFY, &tray);
        }
    }
    void update(bool event = false) {
        if (!prefs.enabled) {
            setInterval(400);
            return;
        }
        const auto now = GetTickCount64();
        auto current = foreground();
        if (current.pid == GetCurrentProcessId() || settings.owns(current.top))
            current = {};
        if (current != target || focusChanged) {
            focusChanged = false;
            invalidate();
            target = current;
        }
        if (!target) {
            setInterval(160);
            return;
        }
        if (now - lastUpdate < 10)
            return;
        lastUpdate = now;
        LASTINPUTINFO input{sizeof(input)};
        bool active = event || (GetLastInputInfo(&input) && GetTickCount() - input.dwTime < 900);
        setInterval(active ? 20 : 100);
        if (!lastMode || now - lastMode >= (active ? 42u : 95u)) {
            reading = readMode(target);
            lastMode = now;
            if (foreground() != target)
                return invalidate();
        }

        auto loc = systemCaret(target);
        if (!loc && !loc.blocked) {
            if (!lastLookup || now - lastLookup >= (active ? 16u : 95u)) {
                automation.request(target, epoch);
                lastLookup = now;
            }
            loc = automation.result(target, epoch);
        }
        auto mode = visibility.visible(reading.mode(), prefs, now);
        if (foreground() != target)
            return invalidate();
        marker.show(loc, mode, target.focus, prefs);
        if (now - lastTip >= 300 || !lastTip) {
            diagnostic = describe(target, reading, loc);
            tip(diagnostic);
            lastTip = now;
        }
    }
    void menu() {
        auto snapshot = diagnostic;
        auto menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, 5, tr(L"设置…", L"Settings…"));
        SetMenuDefaultItem(menu, 5, FALSE);
        AppendMenuW(menu, MF_STRING, 1,
                    prefs.enabled ? tr(L"暂停显示", L"Pause marker") : tr(L"恢复显示", L"Resume marker"));
        AppendMenuW(menu, MF_STRING | (prefs.when == Timing::chinese ? MF_CHECKED : 0), 2,
                    tr(L"仅中文时显示", L"Chinese mode only"));
        AppendMenuW(menu, MF_STRING, 3, tr(L"上次检测结果", L"Last detection result"));
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, 4, tr(L"退出 XCaret", L"Quit XCaret"));
        POINT p{};
        GetCursorPos(&p);
        SetForegroundWindow(host);
        auto cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, host, nullptr);
        DestroyMenu(menu);
        PostMessageW(host, WM_NULL, 0, 0);
        if (cmd == 4) {
            PostMessageW(host, WM_CLOSE, 0, 0);
            return;
        }
        if (cmd == 5)
            return openSettings();
        if (cmd == 3) {
            snapshot += tr(L"\n\nC 中文    E 英文    A 大写    ? 未识别",
                           L"\n\nC Chinese    E English    A Caps Lock    ? Unknown");
            MessageBoxW(host, snapshot.c_str(), tr(L"XCaret · 诊断", L"XCaret · Diagnostics"),
                        MB_OK | MB_ICONINFORMATION);
        }
        if (cmd == 1)
            change(prefs.enabled ? "enabled=0" : "enabled=1");
        if (cmd == 2)
            change(prefs.when == Timing::chinese ? "when=always" : "when=chinese");
        if (cmd == 1 || cmd == 2)
            syncSettings();
    }
};

App* app{};
LRESULT CALLBACK dispatch(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (app) {
        if (m == exportConfig) {
            app->exportPreferences();
            return 0;
        }
        if (m == showSettings) {
            app->openSettings();
            return 0;
        }
        if (m == WM_TIMER && w == saveTimer) {
            app->flush();
            return 0;
        }
        if (m == WM_ENDSESSION && w)
            app->flush();
        if (m == WM_SETTINGCHANGE)
            app->syncSettings();
        if (m == WM_TIMER || m == refresh) {
            if (m == refresh)
                queued = false;
            app->update(m == refresh);
            return 0;
        }
        if (m == trayEvent) {
            if (l == WM_RBUTTONUP)
                app->menu();
            if (l == WM_LBUTTONUP)
                app->openSettings();
            return 0;
        }
        if (m == taskbarCreated) {
            Shell_NotifyIconW(NIM_ADD, &app->tray);
            return 0;
        }
        if (m == WM_DISPLAYCHANGE || m == WM_POWERBROADCAST)
            app->invalidate();
    }
    if (m == WM_CLOSE) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR args, int) {
    if (wcscmp(args, L"--quit") == 0) {
        if (HWND other = FindWindowW(L"XCaret.Host", L"XCaret"))
            PostMessageW(other, WM_CLOSE, 0, 0);
        return 0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HANDLE singleton = CreateMutexW(nullptr, FALSE, L"Local\\XCaret.Desktop.1");
    if (!singleton)
        return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (wcscmp(args, L"--startup") != 0) {
            if (auto other = FindWindowW(L"XCaret.Host", L"XCaret")) {
                DWORD pid{};
                GetWindowThreadProcessId(other, &pid);
                AllowSetForegroundWindow(pid);
                PostMessageW(other, showSettings, 0, 0);
            }
        }
        CloseHandle(singleton);
        return 0;
    }
    WNDCLASSW cls{};
    cls.lpfnWndProc = dispatch;
    cls.lpszClassName = L"XCaret.Host";
    cls.hInstance = instance;
    if (!RegisterClassW(&cls))
        return 1;
    host = CreateWindowExW(WS_EX_TOOLWINDOW, cls.lpszClassName, L"XCaret", WS_POPUP, 0, 0, 0, 0, nullptr,
                           nullptr, instance, nullptr);
    if (!host)
        return 1;
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    {
        App session;
        app = &session;
        app->update();
        if (!wcscmp(args, L"--settings"))
            PostMessageW(host, showSettings, 0, 0);
        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        app = nullptr;
    }
    DestroyWindow(host);
    if (SUCCEEDED(com))
        CoUninitialize();
    CloseHandle(singleton);
    return 0;
}
