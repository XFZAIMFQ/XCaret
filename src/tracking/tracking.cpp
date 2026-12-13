#include "tracking.h"
#include <imm.h>
#include <msctf.h>
#include <wrl/client.h>
#include <algorithm>
#include <cwchar>

namespace xc {
Mode Reading::mode() const {
    if (!lang)
        return Mode::unknown;
    if (caps)
        return Mode::caps;
    if (PRIMARYLANGID(lang) == LANG_ENGLISH)
        return Mode::english;
    if (PRIMARYLANGID(lang) != LANG_CHINESE || open < 0 || conversion < 0)
        return Mode::unknown;
    if (open == 0 && conversion == 0 && !palm)
        return Mode::unknown;
    return open && (conversion & IME_CMODE_NATIVE) ? Mode::chinese : Mode::english;
}

Target foreground() {
    Target t;
    t.top = GetForegroundWindow();
    if (!t.top || IsIconic(t.top))
        return {};
    GUITHREADINFO info{sizeof(info)};
    if (!GetGUIThreadInfo(GetWindowThreadProcessId(t.top, nullptr), &info))
        return {};
    t.focus = info.hwndFocus;
    if (!t.focus)
        return {};
    t.thread = GetWindowThreadProcessId(t.focus, &t.pid);
    if (!IsWindowVisible(t.focus)) {
        // WinUI routes keyboard input through a hidden, zero-sized input site.
        wchar_t cls[64]{};
        DWORD owner{};
        GetWindowThreadProcessId(t.top, &owner);
        if (owner != t.pid || !IsWindowVisible(t.top) || !GetClassNameW(t.focus, cls, 64) ||
            wcscmp(cls, L"InputSiteWindowClass"))
            return {};
    }
    if (info.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_INMOVESIZE))
        return {};
    return t;
}

bool processNamed(HWND window, const wchar_t* name) {
    DWORD pid{};
    GetWindowThreadProcessId(window, &pid);
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process)
        return false;
    wchar_t path[1024]{};
    DWORD n = 1024;
    bool ok = QueryFullProcessImageNameW(process, 0, path, &n);
    CloseHandle(process);
    auto file = wcsrchr(path, L'\\');
    return ok && file && !_wcsicmp(file + 1, name);
}

static bool palmActive() {
    // PalmInput TSF is closed in its internal English mode (both IMC values zero).
    constexpr CLSID palm{0x6573078d, 0xa793, 0x4cd9, {0xa6, 0xe6, 0x0f, 0xfb, 0x01, 0xf3, 0x52, 0x62}};
    Microsoft::WRL::ComPtr<ITfInputProcessorProfileMgr> profiles;
    TF_INPUTPROCESSORPROFILE profile{};
    return SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&profiles))) &&
           profiles->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD, &profile) == S_OK && profile.clsid == palm;
}

Reading readMode(Target t) {
    if (!t)
        return {};
    Reading r;
    r.lang = LOWORD(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(t.thread)));
    r.caps = (GetKeyState(VK_CAPITAL) & 1) != 0;
    if (PRIMARYLANGID(r.lang) != LANG_CHINESE)
        return r;
    HWND ime = ImmGetDefaultIMEWnd(t.focus);
    if (!ime)
        return r;
    auto query = [ime](WPARAM command) {
        DWORD_PTR value{};
        if (!SendMessageTimeoutW(ime, WM_IME_CONTROL, command, 0,
                                 SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_ERRORONEXIT, 15, &value))
            return -1;
        return static_cast<int>(value);
    };
    // Legacy IMC_GETOPENSTATUS / IMC_GETCONVERSIONMODE, absent from recent imm.h.
    r.open = query(0x0005);
    if (r.open >= 0)
        r.conversion = query(0x0001);
    if (!r.open && !r.conversion)
        r.palm = palmActive();
    return r;
}

bool usable(const RECT& b, const RECT& w) {
    const auto h = b.bottom - b.top;
    return h >= 2 && h <= 512 && b.left >= w.left && b.left < w.right && b.top >= w.top && b.top < w.bottom &&
           b.bottom <= w.bottom + 1;
}

Location systemCaret(Target t) {
    if (!t)
        return {};
    wchar_t cls[80]{};
    GetClassNameW(t.focus, cls, 80);
    if ((!_wcsicmp(cls, L"Edit") || !_wcsnicmp(cls, L"RichEdit", 8)) &&
        (GetWindowLongPtrW(t.focus, GWL_STYLE) & ES_PASSWORD))
        return {{}, L"password", true};

    GUITHREADINFO info{sizeof(info)};
    if (!GetGUIThreadInfo(t.thread, &info) || !info.hwndCaret || info.hwndFocus != t.focus)
        return {};
    if (info.hwndCaret != t.focus && !IsChild(t.focus, info.hwndCaret))
        return {};
    RECT box = info.rcCaret, window{};
    MapWindowPoints(info.hwndCaret, nullptr, reinterpret_cast<POINT*>(&box), 2);
    if (!GetWindowRect(t.focus, &window) || !usable(box, window))
        return {};
    return {box, L"Win32"};
}

std::wstring describe(Target t, Reading r, Location l) {
    wchar_t buf[210]{};
    swprintf_s(buf, L"PID %lu | %04X open=%d conv=%d caps=%d | %c | %s (%ld,%ld) h=%ld", t.pid, r.lang,
               r.open, r.conversion, r.caps, static_cast<int>(r.mode()), l.source, l.box.left, l.box.top,
               l.box.bottom - l.box.top);
    return buf;
}
} // namespace xc
