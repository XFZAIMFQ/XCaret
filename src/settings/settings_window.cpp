#include "settings_window.h"
#include <objbase.h>
#include <dwmapi.h>
#include <wrl/client.h>
#include <WebView2.h>
#include <algorithm>
#include <atomic>
#include <cstring>

namespace xc {
namespace {
using Microsoft::WRL::ComPtr;
constexpr wchar_t windowClass[] = L"XCaret.Settings";
constexpr UINT showError = WM_APP + 15;

// Keep callbacks independent of the MSVC-only WRL event.h helpers.
template <class Interface, class A, class B> class Handler final : public Interface {
    std::atomic<ULONG> references{1};
    IID iid;
    std::function<void(A, B)> fn;

  public:
    Handler(REFIID id, std::function<void(A, B)> callback) : iid(id), fn(std::move(callback)) {}
    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++references;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        auto n = --references;
        if (!n)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** value) override {
        if (!value)
            return E_POINTER;
        *value = nullptr;
        if (id != IID_IUnknown && id != iid)
            return E_NOINTERFACE;
        *value = static_cast<Interface*>(this);
        AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Invoke(A a, B b) override {
        fn(a, b);
        return S_OK;
    }
};

template <class Interface, class A, class B>
ComPtr<Interface> callback(REFIID id, std::function<void(A, B)> fn) {
    ComPtr<Interface> result;
    result.Attach(new Handler<Interface, A, B>(id, std::move(fn)));
    return result;
}

std::wstring settingsPage() {
    HMODULE module = GetModuleHandleW(nullptr);
    auto res = FindResourceW(module, MAKEINTRESOURCEW(102), RT_RCDATA);
    if (!res)
        return {};
    const auto bytes = static_cast<int>(SizeofResource(module, res));
    auto text = static_cast<const char*>(LockResource(LoadResource(module, res)));
    if (!text || bytes <= 0)
        return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, bytes, nullptr, 0);
    std::wstring page(n, L' ');
    if (n)
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, bytes, page.data(), n);
    return page;
}
} // namespace

struct SettingsWindow::Impl : std::enable_shared_from_this<Impl> {
    HWND hwnd{};
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> web;
    OnChange change;
    bool chinese{};
    bool ready{};

    void resize() {
        if (!hwnd || !controller)
            return;
        RECT rect{};
        GetClientRect(hwnd, &rect);
        controller->put_Bounds(rect);
    }
    void fail(HRESULT hr) {
        if (hwnd)
            PostMessageW(hwnd, showError, static_cast<WPARAM>(hr), 0);
    }
    static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_NCCREATE) {
            auto self = static_cast<Impl*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            self->hwnd = h;
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        auto self = reinterpret_cast<Impl*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (!self)
            return DefWindowProcW(h, msg, w, l);
        switch (msg) {
        case WM_SIZE:
            self->resize();
            if (self->controller)
                self->controller->put_IsVisible(w != SIZE_MINIMIZED);
            break;
        case WM_MOVE:
            if (self->controller)
                self->controller->NotifyParentWindowPositionChanged();
            break;
        case WM_SETFOCUS:
            if (self->controller)
                self->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
            break;
        case WM_TIMER:
            if (w == 1 && !self->ready) {
                KillTimer(h, 1);
                self->fail(HRESULT_FROM_WIN32(ERROR_TIMEOUT));
            }
            break;
        case WM_GETMINMAXINFO: {
            auto minimum = reinterpret_cast<MINMAXINFO*>(l);
            UINT dpi = GetDpiForWindow(h);
            minimum->ptMinTrackSize = {MulDiv(420, dpi, 96), MulDiv(420, dpi, 96)};
            return 0;
        }
        case WM_DPICHANGED: {
            auto r = reinterpret_cast<RECT*>(l);
            SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            self->resize();
            return 0;
        }
        case showError: {
            wchar_t message[200]{};
            swprintf_s(message,
                       self->chinese
                           ? L"无法打开设置（0x%08X）。请检查 WebView2 Runtime "
                             L"和本地数据目录。\n光标标记仍可通过托盘控制。"
                           : L"Cannot open settings (0x%08X). Check the WebView2 Runtime and local data "
                             L"folder.\nYou can still control the marker from the system tray.",
                       static_cast<unsigned>(w));
            MessageBoxW(h, message, L"XCaret", MB_OK | MB_ICONERROR);
            DestroyWindow(h);
            return 0;
        }
        case WM_DESTROY:
            self->hwnd = nullptr;
            self->ready = false;
            if (self->controller)
                self->controller->Close();
            self->web.Reset();
            self->controller.Reset();
            self->change = {};
            SetWindowLongPtrW(h, GWLP_USERDATA, 0);
            return 0;
        }
        return DefWindowProcW(h, msg, w, l);
    }

    void initialize(ICoreWebView2Controller* created) {
        controller = created;
        HRESULT hr = controller->get_CoreWebView2(&web);
        if (FAILED(hr) || !web)
            return fail(hr);
        ComPtr<ICoreWebView2Settings> options;
        if (SUCCEEDED(web->get_Settings(&options))) {
            options->put_AreDevToolsEnabled(FALSE);
            options->put_AreDefaultContextMenusEnabled(FALSE);
            options->put_IsStatusBarEnabled(FALSE);
            options->put_IsZoomControlEnabled(FALSE);
            options->put_AreHostObjectsAllowed(FALSE);
            options->put_IsWebMessageEnabled(TRUE);
        }
        EventRegistrationToken token{};
        auto guard = callback<ICoreWebView2NavigationStartingEventHandler, ICoreWebView2*,
                              ICoreWebView2NavigationStartingEventArgs*>(
            IID_ICoreWebView2NavigationStartingEventHandler, [initial = true](auto, auto args) mutable {
                LPWSTR uri{};
                args->get_Uri(&uri);
                // NavigateToString starts a data: navigation but commits to about:blank.
                const bool local =
                    uri && (!wcscmp(uri, L"about:blank") || !wcsncmp(uri, L"data:text/html", 14));
                args->put_Cancel(!initial || !local);
                initial = false;
                CoTaskMemFree(uri);
            });
        hr = web->add_NavigationStarting(guard.Get(), &token);
        if (FAILED(hr))
            return fail(hr);
        auto denyPopup = callback<ICoreWebView2NewWindowRequestedEventHandler, ICoreWebView2*,
                                  ICoreWebView2NewWindowRequestedEventArgs*>(
            IID_ICoreWebView2NewWindowRequestedEventHandler,
            [](auto, auto args) { args->put_Handled(TRUE); });
        web->add_NewWindowRequested(denyPopup.Get(), &token);

        auto listener = callback<ICoreWebView2WebMessageReceivedEventHandler, ICoreWebView2*,
                                 ICoreWebView2WebMessageReceivedEventArgs*>(
            IID_ICoreWebView2WebMessageReceivedEventHandler, [weak = weak_from_this()](auto, auto args) {
                auto self = weak.lock();
                if (!self || !self->hwnd)
                    return;
                LPWSTR source{}, payload{};
                args->get_Source(&source);
                bool local = source && !wcscmp(source, L"about:blank");
                CoTaskMemFree(source);
                if (!local || FAILED(args->TryGetWebMessageAsString(&payload)) || !payload)
                    return;
                std::wstring_view data(payload);
                if (data.size() <= iconLength + 7 &&
                    std::all_of(data.begin(), data.end(), [](wchar_t c) { return c >= 32 && c <= 126; })) {
                    std::string message;
                    for (auto ch : data)
                        message.push_back(static_cast<char>(ch));
                    if (message == "ready") {
                        KillTimer(self->hwnd, 1);
                        self->ready = true;
                    }
                    if (self->ready && self->change)
                        self->change(message);
                }
                CoTaskMemFree(payload);
            });
        hr = web->add_WebMessageReceived(listener.Get(), &token);
        if (FAILED(hr))
            return fail(hr);
        resize();
        controller->put_IsVisible(TRUE);
        auto page = settingsPage();
        if (page.empty())
            return fail(E_FAIL);
        hr = web->NavigateToString(page.c_str());
        if (FAILED(hr))
            fail(hr);
    }
    void start(const std::filesystem::path& data) {
        SetTimer(hwnd, 1, 20000, nullptr);
        if (data.empty())
            return fail(E_ACCESSDENIED);
        auto handler = callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, HRESULT,
                                ICoreWebView2Environment*>(
            IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
            [weak = weak_from_this()](HRESULT result, auto env) {
                auto self = weak.lock();
                if (!self || !self->hwnd)
                    return;
                if (FAILED(result) || !env)
                    return self->fail(result);
                auto created = callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, HRESULT,
                                        ICoreWebView2Controller*>(
                    IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
                    [weak](HRESULT status, auto controller) {
                        auto session = weak.lock();
                        if (!session || !session->hwnd) {
                            if (controller)
                                controller->Close();
                            return;
                        }
                        if (FAILED(status) || !controller)
                            return session->fail(status);
                        session->initialize(controller);
                    });
                HRESULT hr = env->CreateCoreWebView2Controller(self->hwnd, created.Get());
                if (FAILED(hr))
                    self->fail(hr);
            });
        HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, (data / L"WebView2").c_str(), nullptr,
                                                              handler.Get());
        if (FAILED(hr))
            fail(hr);
    }
};

SettingsWindow::~SettingsWindow() {
    if (instance && instance->hwnd)
        DestroyWindow(instance->hwnd);
}
HWND SettingsWindow::handle() const {
    return instance ? instance->hwnd : nullptr;
}
bool SettingsWindow::owns(HWND top) const {
    return top && instance && top == instance->hwnd;
}
void SettingsWindow::open(const std::filesystem::path& data, bool chinese, OnChange onChange) {
    if (instance && instance->hwnd) {
        HWND h = instance->hwnd;
        if (IsIconic(h))
            ShowWindow(h, SW_RESTORE);
        SetForegroundWindow(h);
        return;
    }
    auto module = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{sizeof(wc)};
    wc.hInstance = module;
    wc.lpfnWndProc = Impl::proc;
    wc.lpszClassName = windowClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    wc.hIcon = LoadIconW(module, MAKEINTRESOURCEW(101));
    wc.hIconSm = static_cast<HICON>(LoadImageW(module, MAKEINTRESOURCEW(101), IMAGE_ICON,
                                               GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
                                               LR_SHARED));
    RegisterClassExW(&wc);
    instance = std::make_shared<Impl>();
    instance->chinese = chinese;
    instance->change = std::move(onChange);
    POINT point{};
    GetCursorPos(&point);
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST), &monitor);
    RECT area = monitor.rcWork;
    HWND h = CreateWindowExW(0, windowClass, chinese ? L"XCaret  ·  设置" : L"XCaret  ·  Settings",
                             WS_OVERLAPPEDWINDOW, area.left, area.top, 600, 500, nullptr, nullptr, module,
                             instance.get());
    if (!h) {
        MessageBoxW(nullptr, chinese ? L"无法创建设置窗口。" : L"Cannot create the settings window.",
                    L"XCaret", MB_ICONERROR);
        return;
    }
    auto dpi = GetDpiForWindow(h);
    int width = std::min<int>(area.right - area.left, MulDiv(948, dpi, 96));
    int height = std::min<int>(area.bottom - area.top, MulDiv(763, dpi, 96));
    SetWindowPos(h, HWND_TOP, (area.right + area.left - width) / 2, (area.bottom + area.top - height) / 2,
                 width, height, SWP_SHOWWINDOW);
    SetForegroundWindow(h);
    instance->start(data);
}
void SettingsWindow::sync(const Preferences& prefs, std::string_view status, bool canUndo, bool portable) {
    if (!instance || !instance->hwnd || !instance->web || !instance->ready)
        return;
    const bool chinese = chineseUI(prefs.language);
    if (instance->chinese != chinese) {
        instance->chinese = chinese;
        SetWindowTextW(instance->hwnd, chinese ? L"XCaret  ·  设置" : L"XCaret  ·  Settings");
    }
    BOOL dark = prefs.theme == Theme::dark;
    if (prefs.theme == Theme::system) {
        DWORD light = 1, bytes = sizeof(light);
        RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &bytes);
        dark = !light;
    }
    DwmSetWindowAttribute(instance->hwnd, 20, &dark, sizeof(dark));
    std::string message = prefs.serialize() + "locale=" + (chinese ? "zh-CN" : "en") +
                          "\nportable=" + std::to_string(portable) +
                          "\nstartup=" + std::to_string(startsAtLogin()) + "\ndark=" + std::to_string(dark) +
                          "\nundo=" + std::to_string(canUndo) + "\nstatus=" + std::string(status);
    instance->web->PostWebMessageAsString(std::wstring(message.begin(), message.end()).c_str());
}
} // namespace xc
