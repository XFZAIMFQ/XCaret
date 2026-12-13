#include "tracking/automation.h"
#include "tracking/java.h"
#include <objbase.h>
#include <imm.h>
#include <cstdio>
#include <uiautomation.h>
#include <wrl/client.h>
using namespace xc;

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
        el->get_CurrentIsPassword(&password);
        if (!password) {
            el->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&basic));
            el->GetCurrentPatternAs(UIA_TextPattern2Id, IID_PPV_ARGS(&text));
            if (text)
                text->GetCaretRange(&active, &range);
        }
    }
    swprintf_s(
        line,
        L" %s/%s win=%ld,%ld,%ld,%ld caret=%p UIA=%d/%d rect=%ld,%ld,%ld,%ld text=%d/%d active=%d range=%d",
        top, focus, win.left, win.top, win.right, win.bottom, g.hwndCaret, pid, kind, box.left, box.top,
        box.right, box.bottom, basic.Get() != nullptr, text.Get() != nullptr, active, range.Get() != nullptr);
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
    std::wstring previous;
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
                    wprintf(L"Test edit context: open=%d conversion=%lu\n", ImmGetOpenStatus(c), conversion);
                    ImmReleaseContext(demo, c);
                }
            }
        }
        auto target = foreground();
        bool details = argc > 1 && !wcscmp(argv[1], L"--details");
        if (details && argc > 3) {
            DWORD owner{};
            GetWindowThreadProcessId(GetForegroundWindow(), &owner);
            bool match = false;
            for (int j = 3; j < argc; ++j)
                if (static_cast<DWORD>(_wtoi(argv[j])) == owner)
                    match = true;
            if (!match) {
                Sleep(80);
                continue;
            }
        }
        auto loc = systemCaret(target);
        if (argc > 1 && !wcscmp(argv[1], L"--java"))
            loc = javaCaret(target);
        else if (!loc && !loc.blocked)
            loc = accessibleCaret(target);
        auto line = describe(target, readMode(target), loc);
        if (details)
            line += providerInfo(target);
        if (!demo) {
            auto msaa = msaaCaret(target);
            line += L" acc=" + std::to_wstring(msaa.box.left) + L"," + std::to_wstring(msaa.box.top);
            RECT frame{};
            GetWindowRect(target.top, &frame);
            line += L" frame=" + std::to_wstring(frame.left) + L"," + std::to_wstring(frame.top) + L" dpi=" +
                    std::to_wstring(GetDpiForWindow(target.top));
        }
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
        }
        if (line != previous) {
            wprintf(L"%d %s\n", i, line.c_str());
            fflush(stdout);
            previous = line;
        }
        // The edit control must service IME queries between samples.
        if (!demo)
            Sleep(80);
        else {
            const auto until = GetTickCount64() + 80;
            while (IsWindow(demo)) {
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
    }
    if (demo)
        DestroyWindow(demo);
    CoUninitialize();
    return 0;
}
