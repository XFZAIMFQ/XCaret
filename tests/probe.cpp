#include "tracking/automation.h"
#include "tracking/java.h"
#include "probe_log.h"
#include <algorithm>
#include <objbase.h>
#include <imm.h>
#include <tlhelp32.h>
#include <cstdio>
#include <uiautomation.h>
#include <wrl/client.h>
using namespace xc;
using namespace probe;

static DWORD started;
static std::vector<DWORD> owners;
static unsigned events;

static bool allowed(DWORD pid) {
    return owners.empty() || std::find(owners.begin(), owners.end(), pid) != owners.end();
}

static std::wstring appName(DWORD pid) {
    static DWORD cached{};
    static std::wstring name;
    if (pid && pid == cached && !name.empty())
        return name;
    wchar_t path[1024]{};
    DWORD size = 1024;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    bool ok = process && QueryFullProcessImageNameW(process, 0, path, &size);
    if (process)
        CloseHandle(process);
    auto file = ok ? wcsrchr(path, L'\\') : nullptr;
    std::wstring exe = file ? file + 1 : L"?";
    if (!file && pid) {
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W entry{sizeof(entry)};
            for (BOOL found = Process32FirstW(snapshot, &entry); found;
                 found = Process32NextW(snapshot, &entry)) {
                if (entry.th32ProcessID == pid) {
                    exe = entry.szExeFile;
                    break;
                }
            }
            CloseHandle(snapshot);
        }
    }
    if (exe == L"?") {
        wchar_t cls[96]{};
        if (GetClassNameW(GetForegroundWindow(), cls, 96))
            exe = std::wstring(L"[class:") + cls + L"]";
    }
    cached = pid;
    name = L"app=" + exe + L" pid=" + to_wstring(pid);
    return name;
}

// Wide console output and UTF-8 redirection, independent of the CRT's %s convention.
static void emit(DWORD tick, const std::wstring& line) {
    auto out = to_wstring(tick - started) + L"ms " + line + L"\n";
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode{}, written{};
    if (GetConsoleMode(handle, &mode)) {
        WriteConsoleW(handle, out.data(), static_cast<DWORD>(out.size()), &written, nullptr);
        return;
    }
    std::string bytes(out.size() * 4, '\0');
    int n = WideCharToMultiByte(CP_UTF8, 0, out.data(), static_cast<int>(out.size()), bytes.data(),
                                static_cast<int>(bytes.size()), nullptr, nullptr);
    fwrite(bytes.data(), 1, n, stdout);
    fflush(stdout);
}

static LRESULT CALLBACK inputProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_INPUT) {
        RAWINPUT raw{};
        UINT size = sizeof(raw);
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(l), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) ==
            UINT(-1))
            return 0;
        std::vector<std::wstring> actions;
        if (raw.header.dwType == RIM_TYPEKEYBOARD) {
            if (auto key = arrow(raw.data.keyboard))
                actions.emplace_back(std::wstring(L"key=") + key);
        } else if (raw.header.dwType == RIM_TYPEMOUSE) {
            actions = mouseActions(raw.data.mouse);
        }
        if (!actions.empty()) {
            DWORD pid{};
            GetWindowThreadProcessId(GetForegroundWindow(), &pid);
            DWORD tick = GetMessageTime();
            DWORD xy = GetMessagePos();
            auto mouse =
                raw.header.dwType == RIM_TYPEMOUSE
                    ? L" mouse=" + point(static_cast<SHORT>(LOWORD(xy)), static_cast<SHORT>(HIWORD(xy)))
                    : L"";
            if (allowed(pid))
                for (auto& action : actions)
                    emit(tick,
                         L"INPUT #" + to_wstring(++events) + L" " + appName(pid) + L" " + action + mouse);
        }
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

static HWND listen() {
    WNDCLASSW cls{};
    cls.lpfnWndProc = inputProc;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"XCaret.Probe.Input";
    if (!RegisterClassW(&cls))
        return nullptr;
    HWND sink = CreateWindowExW(0, cls.lpszClassName, nullptr, 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                                cls.hInstance, nullptr);
    if (!sink)
        return nullptr;
    RAWINPUTDEVICE devices[] = {{1, 2, RIDEV_INPUTSINK, sink}, {1, 6, RIDEV_INPUTSINK, sink}};
    if (!RegisterRawInputDevices(devices, 2, sizeof(RAWINPUTDEVICE))) {
        DestroyWindow(sink);
        return nullptr;
    }
    return sink;
}

// Do not query names, values or text. Only report provider geometry and capability flags.
static std::wstring providerInfo(Target target) {
    if (!target) {
        target.top = GetForegroundWindow();
        GUITHREADINFO raw{sizeof(raw)};
        GetGUIThreadInfo(GetWindowThreadProcessId(target.top, nullptr), &raw);
        target.focus = raw.hwndFocus;
        target.thread = GetWindowThreadProcessId(target.focus, &target.pid);
    }
    using Microsoft::WRL::ComPtr;
    static ComPtr<IUIAutomation> uia;
    if (!uia)
        CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&uia));
    wchar_t top[96]{}, focus[96]{}, line[600]{};
    GetClassNameW(target.top, top, 96);
    GetClassNameW(target.focus, focus, 96);
    GUITHREADINFO g{sizeof(g)};
    GetGUIThreadInfo(target.thread, &g);
    RECT win{}, box{};
    GetWindowRect(target.focus, &win);
    int pid{}, kind{};
    BOOL active{}, password{};
    ComPtr<IUIAutomationElement> el;
    ComPtr<IUIAutomationTextPattern2> text;
    ComPtr<IUIAutomationTextRange> range;
    ComPtr<IUIAutomationTextPattern> basic;
    if (uia && SUCCEEDED(uia->GetFocusedElement(&el)) && el) {
        el->get_CurrentProcessId(&pid);
        el->get_CurrentControlType(&kind);
        el->get_CurrentBoundingRectangle(&box);
        if (SUCCEEDED(el->get_CurrentIsPassword(&password)) && !password) {
            el->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&basic));
            el->GetCurrentPatternAs(UIA_TextPattern2Id, IID_PPV_ARGS(&text));
            if (text)
                text->GetCaretRange(&active, &range);
        }
    }
    swprintf_s(line,
               L" class=%ls/%ls win=%ld,%ld,%ld,%ld hwndCaret=%p UIA=%d/%d rect=%ld,%ld,%ld,%ld text=%d/%d "
               L"active=%d range=%d",
               top, focus, win.left, win.top, win.right, win.bottom, g.hwndCaret, pid, kind, box.left,
               box.top, box.right, box.bottom, basic.Get() != nullptr, text.Get() != nullptr, active,
               range.Get() != nullptr);
    return std::wstring(line) + L" visible=" + std::to_wstring(IsWindowVisible(target.focus));
}

int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    bool edit = argc > 1 && !wcscmp(argv[1], L"--edit");
    HWND demo{};
    if (edit) {
        demo = CreateWindowExW(0, L"EDIT", L"XCaret   123456789",
                               WS_OVERLAPPEDWINDOW | WS_VISIBLE | ES_MULTILINE, 300, 300, 480, 180, nullptr,
                               nullptr, GetModuleHandleW(nullptr), nullptr);
        SetForegroundWindow(demo);
        SetFocus(demo);
    }
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    started = GetTickCount();
    bool details = argc > 1 && !wcscmp(argv[1], L"--details");
    bool java = argc > 1 && !wcscmp(argv[1], L"--java");
    if (details)
        for (int j = 3; j < argc; ++j)
            owners.push_back(wcstoul(argv[j], nullptr, 10));
    HWND sink = details ? listen() : nullptr;
    if (details)
        emit(started, sink ? L"DETAILS input=click,wheel,arrows coordinates=screen-px"
                           : L"WARNING input unavailable, sampling caret only");
    std::wstring previous, previousInfo;
    Location last{};
    Target lastTarget{};
    DWORD printed{};
    unsigned seen{};
    int count = argc > 2 ? _wtoi(argv[2]) : 100;
    for (int i = 0; i < count; ++i) {
        MSG m{};
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (demo) {
            if (!IsWindow(demo))
                break;
            int offset = (i / 5) % 17;
            SendMessageW(demo, EM_SETSEL, offset, offset);
            if (i == 4 || i == 10 || i == 16) {
                HIMC c = ImmGetContext(demo);
                if (c) {
                    DWORD conversion{}, sentence{};
                    ImmGetConversionStatus(c, &conversion, &sentence);
                    emit(GetTickCount(), L"EDIT open=" + to_wstring(ImmGetOpenStatus(c)) + L" conversion=" +
                                             to_wstring(conversion));
                    ImmReleaseContext(demo, c);
                }
            }
        }
        DWORD pid{};
        auto top = GetForegroundWindow();
        GetWindowThreadProcessId(top, &pid);
        if (!allowed(pid)) {
            previous.clear();
            previousInfo.clear();
            last = {};
            Sleep(80);
            continue;
        }
        auto target = foreground();
        DWORD tick = GetTickCount();
        auto sequence = events;
        auto native = systemCaret(target);
        auto loc = native;
        JavaGeometry geometry{};
        if (!native.blocked) {
            if (java)
                loc = javaCaret(target, &geometry);
            else if (!loc)
                loc = accessibleCaret(target, &geometry);
        }
        auto reading = readMode(target);
        auto app = appName(pid);
        auto line = app + L" " + caret(loc);
        auto change = delta(target == lastTarget ? last : Location{}, loc);
        std::wstring info;
        if (!demo && !loc.blocked) {
            auto msaa = msaaCaret(target);
            line += L" Win32=" + position(native) + L" MSAA=" + position(msaa);
            if ((details || java) && javaWindow(target.top)) {
                if (native && !java)
                    javaCaret(target, &geometry);
                auto view = geometry.viewport;
                line += L" JAB=" + position({geometry.caret});
                line += L" viewport=";
                line +=
                    IsRectEmpty(&view) ? L"-" : point(view.left, view.top) + point(view.right, view.bottom);
            }
        }
        if (details && !loc.blocked)
            info = providerInfo(target);
        RECT frame{};
        GetWindowRect(target.top, &frame);
        auto context = L" frame=" + point(frame.left, frame.top) + L" dpi=" +
                       to_wstring(GetDpiForWindow(target.top)) + L" lang=" + to_wstring(reading.lang) +
                       L" open=" + to_wstring(reading.open) + L" conv=" + to_wstring(reading.conversion) +
                       L" caps=" + to_wstring(reading.caps);
        if (details)
            info += context;
        else
            line += context;
        line += L" mode=";
        line += static_cast<wchar_t>(reading.mode());
        HWND marker = FindWindowW(L"Static", L"XCaret.Marker");
        if (marker && IsWindowVisible(marker)) {
            if (details) {
                auto root = GetAncestor(target.focus, GA_ROOT);
                bool covered = false;
                int limit = 512;
                for (HWND h = GetWindow(marker, GW_HWNDPREV); h && limit-- > 0;
                     h = GetWindow(h, GW_HWNDPREV)) {
                    if (h == root) {
                        covered = true;
                        break;
                    }
                }
                line += covered ? L" behind" : L" front";
            }
            RECT mbox{};
            GetWindowRect(marker, &mbox);
            line += L" marker=" + std::to_wstring((mbox.left + mbox.right) / 2) + L"," +
                    std::to_wstring(mbox.top);
            line += L" size=" + std::to_wstring(mbox.right - mbox.left) + L"x" +
                    std::to_wstring(mbox.bottom - mbox.top);
        } else {
            line += L" marker=hidden";
        }
        if (GetForegroundWindow() != top || (target && target.top != top)) {
            last = {};
            previous.clear();
            continue;
        }
        if (target != lastTarget || info != previousInfo || line != previous ||
            (details && (sequence != seen || tick - printed >= 500))) {
            emit(tick,
                 L"SAMPLE " + to_wstring(i) + L" after=#" + to_wstring(sequence) + L" " + line + change);
            if (!info.empty() && (info != previousInfo || target != lastTarget))
                emit(tick, L"PROVIDER " + app + info);
            previousInfo = info;
            previous = line;
            seen = sequence;
            printed = tick;
        }
        last = loc;
        lastTarget = target;
        // Service raw input, JAB and the demo edit control between samples.
        const auto until = GetTickCount64() + (details ? 40 : 80);
        for (;;) {
            auto now = GetTickCount64();
            if (now >= until)
                break;
            MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(until - now), QS_ALLINPUT,
                                        MWMO_INPUTAVAILABLE);
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
        }
    }
    if (sink)
        DestroyWindow(sink);
    if (demo)
        DestroyWindow(demo);
    CoUninitialize();
    return 0;
}
