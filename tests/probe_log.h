#pragma once
#include "tracking/tracking.h"
#include <vector>

namespace probe {
using std::to_wstring;

inline std::wstring point(LONG x, LONG y) {
    return L"(" + to_wstring(x) + L"," + to_wstring(y) + L")";
}

inline std::wstring position(xc::Location loc) {
    return loc ? point(loc.box.left, loc.box.top) : L"-";
}

inline std::wstring caret(xc::Location loc) {
    std::wstring state = loc.blocked     ? L"blocked"
                         : loc.offscreen ? L"offscreen"
                         : loc           ? L"found"
                                         : L"missing";
    return L"state=" + state + L" source=" + loc.source + L" caret=" + position(loc) +
           (loc ? L" h=" + to_wstring(loc.box.bottom - loc.box.top) : L"");
}

inline std::wstring delta(xc::Location before, xc::Location after) {
    if (!before || !after)
        return L" dx=- dy=-";
    return L" dx=" + to_wstring(after.box.left - before.box.left) + L" dy=" +
           to_wstring(after.box.top - before.box.top);
}

// Keep only navigation key presses. Never translate input to characters.
inline const wchar_t* arrow(const RAWKEYBOARD& key) {
    if (key.Flags & RI_KEY_BREAK)
        return nullptr;
    switch (key.VKey) {
    case VK_LEFT:
        return L"Left";
    case VK_RIGHT:
        return L"Right";
    case VK_UP:
        return L"Up";
    case VK_DOWN:
        return L"Down";
    default:
        return nullptr;
    }
}

inline std::vector<std::wstring> mouseActions(const RAWMOUSE& mouse) {
    std::vector<std::wstring> actions;
    auto flags = mouse.usButtonFlags;
    if (flags & RI_MOUSE_LEFT_BUTTON_DOWN)
        actions.emplace_back(L"click=Left");
    if (flags & RI_MOUSE_RIGHT_BUTTON_DOWN)
        actions.emplace_back(L"click=Right");
    if (flags & RI_MOUSE_MIDDLE_BUTTON_DOWN)
        actions.emplace_back(L"click=Middle");
    int amount = static_cast<SHORT>(mouse.usButtonData);
    if (flags & RI_MOUSE_WHEEL)
        actions.emplace_back(std::wstring(amount > 0 ? L"wheel=Up" : L"wheel=Down") + L" delta=" +
                             to_wstring(amount));
    if (flags & RI_MOUSE_HWHEEL)
        actions.emplace_back(std::wstring(amount > 0 ? L"wheel=Right" : L"wheel=Left") + L" delta=" +
                             to_wstring(amount));
    return actions;
}
} // namespace probe
