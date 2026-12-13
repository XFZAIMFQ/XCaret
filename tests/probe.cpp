#include "tracking/automation.h"
#include "tracking/java.h"
#include <objbase.h>
#include <imm.h>
#include <cstdio>
using namespace xc;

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
        auto loc = systemCaret(target);
        if (argc > 1 && !wcscmp(argv[1], L"--java"))
            loc = javaCaret(target);
        else if (!loc && !loc.blocked)
            loc = accessibleCaret(target);
        auto line = describe(target, readMode(target), loc);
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
