#pragma once
#include "settings/preferences.h"

namespace xc {
class Marker {
    HWND window{};
    HWND lastFocus{};
    bool search{};
    Mode shown = Mode::unknown;
    UINT lastDpi{};
    int size{};
    POINT position{};
    Style style{};
    bool paint(Mode mode, const Style& next, POINT at, SIZE dimensions, int pixels);

  public:
    Marker();
    ~Marker();
    void hide();
    void show(Location loc, Mode mode, HWND focus, const Preferences& prefs);
};
} // namespace xc
