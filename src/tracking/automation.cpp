#include "automation.h"
#include "java.h"
#include <oleacc.h>
#include <uiautomation.h>
#include <wrl/client.h>
#include <cmath>
#include <thread>

namespace xc {
using Microsoft::WRL::ComPtr;
using Range = IUIAutomationTextRange;

static Location bounds(Range* range, RECT window, bool trailing = false) {
    SAFEARRAY* array{};
    if (FAILED(range->GetBoundingRectangles(&array)) || !array)
        return {};
    Location answer;
    double* p{};
    if (SafeArrayGetDim(array) == 1 && array->rgsabound[0].cElements == 4 &&
        array->cbElements == sizeof(double) &&
        SUCCEEDED(SafeArrayAccessData(array, reinterpret_cast<void**>(&p)))) {
        if (p[2] >= 0 && p[2] <= 256 && p[3] >= 2 && p[3] <= 512 && std::abs(p[0]) < 1000000 &&
            std::abs(p[1]) < 1000000) {
            LONG x = std::lround(p[0] + (trailing ? p[2] : 0));
            RECT b{x, std::lround(p[1]), x + 1, std::lround(p[1] + p[3])};
            if (usable(b, window))
                answer = {b, L"UIA"};
        }
        SafeArrayUnaccessData(array);
    }
    SafeArrayDestroy(array);
    return answer;
}

Location serialStart(RECT edit, UINT dpi) {
    if (!dpi || IsRectEmpty(&edit))
        return {};
    // SerialDebug's multiline send box has no adjacent glyph in an empty document.
    LONG x = edit.left + MulDiv(11, dpi, 96);
    LONG y = edit.top + MulDiv(6, dpi, 96);
    RECT box{x, y, x + 1, y + MulDiv(19, dpi, 96)};
    return usable(box, edit) ? Location{box, L"SerialStart"} : Location{};
}

static Location textCaret(IUIAutomationElement* e, RECT window, HWND inputSite) {
    ComPtr<IUIAutomationTextPattern2> p2;
    ComPtr<Range> range;
    BOOL active{};
    if (SUCCEEDED(e->GetCurrentPatternAs(UIA_TextPattern2Id, IID_PPV_ARGS(&p2))) && p2) {
        if (SUCCEEDED(p2->GetCaretRange(&active, &range)) && !active)
            return {};
    }
    if (!range) {
        ComPtr<IUIAutomationTextPattern> p;
        ComPtr<IUIAutomationTextRangeArray> selections;
        if (FAILED(e->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&p))) || !p ||
            FAILED(p->GetSelection(&selections)) || !selections ||
            FAILED(selections->GetElement(0, &range)) || !range)
            return {};
        int diff{};
        if (FAILED(range->CompareEndpoints(TextPatternRangeEndpoint_Start, range.Get(),
                                           TextPatternRangeEndpoint_End, &diff)) ||
            diff)
            return {};
    }
    if (auto b = bounds(range.Get(), window))
        return b;
    // Degenerate ranges often have no geometry. Only move a clone, never the selection.
    for (int direction : {1, -1}) {
        ComPtr<Range> neighbor;
        int moved{};
        auto side = direction > 0 ? TextPatternRangeEndpoint_End : TextPatternRangeEndpoint_Start;
        if (SUCCEEDED(range->Clone(&neighbor)) && neighbor &&
            SUCCEEDED(neighbor->MoveEndpointByUnit(side, TextUnit_Character, direction, &moved)) && moved)
            if (auto b = bounds(neighbor.Get(), window, direction < 0))
                return b;
    }
    if (inputSite && active && p2 && processNamed(inputSite, L"SerialDebug.exe")) {
        CONTROLTYPEID kind{};
        ComPtr<Range> document;
        int diff{};
        if (SUCCEEDED(e->get_CurrentControlType(&kind)) && kind == UIA_EditControlTypeId &&
            SUCCEEDED(p2->get_DocumentRange(&document)) && document &&
            SUCCEEDED(document->CompareEndpoints(TextPatternRangeEndpoint_Start, document.Get(),
                                                 TextPatternRangeEndpoint_End, &diff)) &&
            !diff)
            return serialStart(window, GetDpiForWindow(inputSite));
    }
    return {};
}

RECT textViewport(RECT focus, RECT element, RECT frame) {
    if (!IsRectEmpty(&focus))
        return focus;
    RECT visible{};
    IntersectRect(&visible, &element, &frame);
    return visible;
}

// CLion's MSAA caret can stay at the last click while the editor scrolls.
// Only use it when the bridge cannot provide a definitive answer.
static Location javaOrMsaa(Target t, JavaGeometry* diagnostic) {
    auto jab = javaCaret(t, diagnostic);
    if (jab.canFallback()) {
        if (auto fallback = msaaCaret(t))
            return fallback;
    }
    return jab;
}

Location visibleCodeCaret(Location caret, RECT edit) {
    // VS Code collapses its wide input element to a thin strip when the
    // insertion point scrolls out of view. MSAA still reports a full line.
    if (caret && !IsRectEmpty(&edit)) {
        const auto height = caret.box.bottom - caret.box.top;
        if (edit.bottom - edit.top <= height / 4 && edit.right - edit.left >= 3 * height)
            return {{}, L"Code-offscreen", false, true};
    }
    return caret;
}

static Location checkCodeEdit(Target t, IUIAutomationElement* element, Location caret) {
    // Avoid opening the foreground process on every sample.
    thread_local Target previous{};
    thread_local bool code{};
    if (t != previous) {
        previous = t;
        code = processNamed(t.focus, L"Code.exe");
    }
    CONTROLTYPEID kind{};
    RECT edit{};
    if (code && SUCCEEDED(element->get_CurrentControlType(&kind)) && kind == UIA_EditControlTypeId &&
        SUCCEEDED(element->get_CurrentBoundingRectangle(&edit)))
        return visibleCodeCaret(caret, edit);
    return caret;
}

Location accessibleCaret(Target t, JavaGeometry* diagnostic) {
    RECT window{};
    if (!t || !GetWindowRect(t.focus, &window))
        return {};
    thread_local ComPtr<IUIAutomation> automation;
    if (!automation)
        CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&automation));
    ComPtr<IUIAutomationElement> element;
    if (automation && SUCCEEDED(automation->GetFocusedElement(&element)) && element) {
        int pid{};
        BOOL password{};
        if (FAILED(element->get_CurrentProcessId(&pid)) || static_cast<DWORD>(pid) != t.pid)
            return {};
        bool checked = SUCCEEDED(element->get_CurrentIsPassword(&password));
        if (checked && password)
            return {{}, L"password", true};
        if (javaWindow(t.top))
            return javaOrMsaa(t, diagnostic);
        // Chromium may expose a UIA range anchored at column zero while its
        // MSAA caret tracks the real visual column, including empty lines.
        if (auto l = msaaCaret(t))
            return checkCodeEdit(t, element.Get(), l);
        // XAML input sites (including Windows Terminal) can hold keyboard
        // focus with a zero-sized HWND. Bound the UIA text to its host frame.
        bool inputSite = IsRectEmpty(&window);
        if (inputSite) {
            RECT box{}, frame{};
            if (FAILED(element->get_CurrentBoundingRectangle(&box)) || !GetWindowRect(t.top, &frame))
                return {};
            window = textViewport(window, box, frame);
            if (IsRectEmpty(&window))
                return {};
        }
        auto caret = textCaret(element.Get(), window, inputSite && checked ? t.focus : nullptr);
        return caret ? checkCodeEdit(t, element.Get(), caret) : caret;
    }
    return javaWindow(t.top) ? javaOrMsaa(t, diagnostic) : msaaCaret(t);
}

Location msaaCaret(Target t) {
    RECT window{};
    if (!t || !GetWindowRect(t.focus, &window))
        return {};
    ComPtr<IAccessible> acc;
    if (SUCCEEDED(AccessibleObjectFromWindow(t.focus, static_cast<DWORD>(OBJID_CARET), IID_PPV_ARGS(&acc))) &&
        acc) {
        VARIANT self{};
        self.vt = VT_I4;
        self.lVal = CHILDID_SELF;
        LONG x{}, y{}, w{}, h{};
        if (acc->accLocation(&x, &y, &w, &h, self) == S_OK) {
            RECT b{x, y, x + w, y + h};
            if (usable(b, window))
                return {b, L"MSAA"};
        }
    }
    return {};
}

struct Automation::State {
    std::mutex mutex;
    HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    ~State() {
        if (ready)
            CloseHandle(ready);
    }
    Target wanted{}, completed{};
    unsigned epoch{}, finished{};
    bool stop{};
    Location answer;
    ULONGLONG stamp{};
};

Automation::Automation() : state(std::make_shared<State>()) {
    if (!state->ready)
        return;
    std::thread([s = state] {
        if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
            return;
        for (;;) {
            // JAB's hidden message window must keep processing JVM notifications
            // even after focus leaves Java. Never do this on the tray thread.
            DWORD status =
                MsgWaitForMultipleObjectsEx(1, &s->ready, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            if (status == WAIT_OBJECT_0 + 1) {
                pumpJavaMessages();
                continue;
            }
            if (status != WAIT_OBJECT_0)
                break;
            std::unique_lock lock(s->mutex);
            if (s->stop)
                break;
            auto target = s->wanted;
            auto epoch = s->epoch;
            lock.unlock();
            auto started = GetTickCount64();
            auto answer = accessibleCaret(target);
            lock.lock();
            s->completed = target;
            s->finished = epoch;
            s->answer = answer;
            s->stamp = started;
        }
        CoUninitialize();
    }).detach();
}
Automation::~Automation() {
    std::lock_guard lock(state->mutex);
    state->stop = true;
    if (state->ready)
        SetEvent(state->ready);
}
void Automation::request(Target t, unsigned epoch) {
    std::lock_guard lock(state->mutex);
    state->wanted = t;
    state->epoch = epoch;
    if (state->ready)
        SetEvent(state->ready);
}
Location Automation::result(Target t, unsigned epoch) {
    std::lock_guard lock(state->mutex);
    if (state->completed == t && state->finished == epoch && GetTickCount64() - state->stamp < 350)
        return state->answer;
    return {};
}
} // namespace xc
