#include "java.h"
#include <shellscalingapi.h>
#include <cstdint>
#include <cstring>
#include <filesystem>

namespace xc {
namespace {
// The Windows x64 ABI in OpenJDK's include/win32/bridge/AccessBridgePackages.h.
// Load it dynamically so that non-Java applications need no JDK at all.
using Context = int64_t;
struct TextInfo {
    int count, caret, atPoint;
};
struct TextRect {
    int x, y, width, height;
};
struct ContextInfo {
    wchar_t name[1024], description[1024], role[256], roleUS[256], states[256], statesUS[256];
    int index, children, x, y, width, height;
    BOOL component, action, selection, text, interfaces;
};

template <typename T> bool bindFunction(HMODULE lib, const char* name, T& fn) {
    auto proc = GetProcAddress(lib, name);
    static_assert(sizeof(T) == sizeof(proc));
    std::memcpy(&fn, &proc, sizeof(fn));
    return fn != nullptr;
}

struct Bridge {
    void (*run)(){};
    BOOL (*focused)(HWND, long*, Context*){};
    BOOL (*details)(long, Context, ContextInfo*){};
    Context (*parentWithRole)(long, Context, const wchar_t*){};
    Context (*topLevel)(long, Context){};
    BOOL (*textInfo)(long, Context, TextInfo*, int, int){};
    BOOL (*caret)(long, Context, TextRect*, int){};
    BOOL (*character)(long, Context, TextRect*, int){};
    void (*release)(long, Context){};
    bool ready{};

    Bridge() {
        namespace fs = std::filesystem;
        wchar_t dir[32768]{};
        auto n = GetEnvironmentVariableW(L"JAVA_HOME", dir, 32768);
        fs::path home = n && n < 32768 ? fs::path(dir) : fs::path();
        n = GetEnvironmentVariableW(L"XCARET_JAVA_HOME", dir, 32768);
        fs::path jbr = n && n < 32768 ? fs::path(dir) : fs::path();
        for (auto& root : {jbr, home}) {
            if (!root.is_absolute())
                continue;
            auto dll = root / "bin" / "windowsaccessbridge-64.dll";
            auto lib = LoadLibraryExW(dll.c_str(), nullptr,
                                      LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (!lib)
                continue;
            ready = bindFunction(lib, "Windows_run", run) &&
                    bindFunction(lib, "getAccessibleContextWithFocus", focused) &&
                    bindFunction(lib, "getAccessibleContextInfo", details) &&
                    bindFunction(lib, "getAccessibleTextInfo", textInfo) &&
                    bindFunction(lib, "getCaretLocation", caret) &&
                    bindFunction(lib, "getAccessibleTextRect", character) &&
                    bindFunction(lib, "releaseJavaObject", release);
            if (ready) {
                bindFunction(lib, "getParentWithRole", parentWithRole);
                bindFunction(lib, "getTopLevelObject", topLevel);
                run();
                break;
            }
            FreeLibrary(lib);
        }
    }
};

// Parent lookups return a new bridge reference, even for the same component.
static RECT componentBounds(Bridge& api, long vm, Context component, const wchar_t* role = nullptr) {
    if (!component)
        return {};
    ContextInfo info{};
    bool ok = api.details(vm, component, &info);
    api.release(vm, component);
    if (!ok || (role && wcscmp(info.roleUS, role)) || info.width <= 0 || info.height <= 0)
        return {};
    return {info.x, info.y, info.x + info.width, info.y + info.height};
}

static RECT editorViewport(Bridge& api, long vm, Context context, Target t, RECT frame, RECT monitor,
                           UINT dpi) {
    if (!api.parentWithRole)
        return {};
    RECT view{};
    for (auto role : {L"viewport", L"scroll pane"}) {
        view = componentBounds(api, vm, api.parentWithRole(vm, context, role), role);
        if (!IsRectEmpty(&view))
            break;
    }
    if (IsRectEmpty(&view) || dpi == 96)
        return view;
    // JBR 25 returns device pixels for component bounds, older JDKs use AWT
    // units. Compare the Java top-level width with the native window once.
    thread_local Target previous{};
    thread_local UINT lastDpi{};
    thread_local bool logical{};
    if (previous != t || lastDpi != dpi) {
        if (!api.topLevel)
            return {};
        auto root = componentBounds(api, vm, api.topLevel(vm, context));
        if (IsRectEmpty(&root))
            return {};
        LONG native = frame.right - frame.left;
        LONG width = root.right - root.left;
        logical = std::abs(MulDiv(width, dpi, 96) - native) < std::abs(width - native);
        previous = t;
        lastDpi = dpi;
    }
    if (!logical)
        return view;
    auto start = javaCaretBox({view.left, view.top}, 0, monitor, dpi);
    auto end = javaCaretBox({view.right, view.bottom}, 0, monitor, dpi);
    return {start.left, start.top, end.left, end.top};
}
} // namespace

bool javaWindow(HWND hwnd) {
    wchar_t name[64]{};
    return GetClassNameW(hwnd, name, 64) && !_wcsnicmp(name, L"SunAwt", 6);
}

void pumpJavaMessages() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

RECT javaCaretBox(POINT position, int height, RECT monitor, UINT dpi) {
    auto scale = [dpi](LONG p, LONG origin) { return origin + MulDiv(p - origin, dpi, 96); };
    auto x = scale(position.x, monitor.left);
    auto y = scale(position.y, monitor.top);
    return {x, y, x + 1, y + MulDiv(height, dpi, 96)};
}

Location visibleJavaCaret(JavaGeometry geometry, RECT frame) {
    if (!usable(geometry.caret, frame))
        return {{}, L"JAB-outside", false, true};
    if (!IsRectEmpty(&geometry.viewport) && !usable(geometry.caret, geometry.viewport))
        return {{}, L"JAB-offscreen", false, true};
    return {geometry.caret, L"JAB"};
}

Location javaCaret(Target t, JavaGeometry* diagnostic) {
    if (!t || !javaWindow(t.top))
        return {};
    thread_local Bridge api;
    if (!api.ready)
        return {{}, L"JAB-unavailable"};
    pumpJavaMessages();
    long vm{};
    Context context{};
    if (!api.focused(t.top, &vm, &context) || !context)
        return {{}, L"JAB-no-focus"};
    struct Release {
        Bridge& bridge;
        long vm;
        Context context;
        ~Release() {
            bridge.release(vm, context);
        }
    } release{api, vm, context};

    ContextInfo info{};
    if (!api.details(vm, context, &info) || !info.text)
        return {{}, L"JAB-no-text"};
    if (!wcscmp(info.roleUS, L"password text"))
        return {{}, L"password", true};
    TextInfo text{};
    if (!api.textInfo(vm, context, &text, info.x, info.y) || text.caret < 0)
        return {{}, L"JAB-no-index"};
    TextRect pos{};
    if ((!api.caret(vm, context, &pos, text.caret) || pos.height < 2) &&
        !api.character(vm, context, &pos, text.caret))
        return {{}, L"JAB-no-location"};
    // JetBrains Runtime returns AWT coordinates in user space, relative to
    // the display origin. Never scale the absolute virtual desktop origin.
    MONITORINFO monitor{sizeof(monitor)};
    auto display = MonitorFromWindow(t.top, MONITOR_DEFAULTTONEAREST);
    if (!GetMonitorInfoW(display, &monitor))
        return {};
    // DPI-virtualized Swing dialogs (CubeMX) report 96 even on a 150% display.
    UINT dpi{}, dy{};
    if (FAILED(GetDpiForMonitor(display, MDT_EFFECTIVE_DPI, &dpi, &dy)))
        dpi = GetDpiForWindow(t.top);
    RECT box = javaCaretBox({pos.x, pos.y}, pos.height, monitor.rcMonitor, dpi), frame{};
    if (!GetWindowRect(t.top, &frame))
        return {{}, L"JAB-outside", false, true};
    JavaGeometry geometry{box, editorViewport(api, vm, context, t, frame, monitor.rcMonitor, dpi)};
    if (diagnostic)
        *diagnostic = geometry;
    return visibleJavaCaret(geometry, frame);
}
} // namespace xc
