#pragma once
#include <windows.h>
#include <optional>
#include <string>

namespace xc {
enum class Mode : char { unknown = '?', chinese = 'C', english = 'E', caps = 'A' };
struct Reading {
    LANGID lang = 0;
    int open = -1;
    int conversion = -1;
    bool caps = false;
    bool palm = false;
    Mode mode() const;
};

struct Target {
    HWND top{}, focus{};
    DWORD pid{}, thread{};
    bool operator==(const Target&) const = default;
    explicit operator bool() const {
        return top && focus && pid && thread;
    }
};

struct Location {
    RECT box{};
    const wchar_t* source = L"none";
    bool blocked = false;
    bool offscreen = false;
    explicit operator bool() const {
        return !blocked && !offscreen && box.bottom > box.top;
    }
    bool canFallback() const {
        return !blocked && !offscreen && !*this;
    }
};

Target foreground();
bool processNamed(HWND window, const wchar_t* name);
Reading readMode(Target target);
bool usable(const RECT& box, const RECT& window);
Location systemCaret(Target target);
std::wstring describe(Target target, Reading reading, Location location);
} // namespace xc
