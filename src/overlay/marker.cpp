#include "marker.h"
#include <shellscalingapi.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace xc {
Marker::Marker() {
    window = CreateWindowExW(
        WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT, L"STATIC",
        L"XCaret.Marker", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
}
Marker::~Marker() {
    DestroyWindow(window);
}

void Marker::hide() {
    lastFocus = nullptr;
    if (shown != Mode::unknown)
        ShowWindow(window, SW_HIDE);
    shown = Mode::unknown;
}

// Supersample a small outlined symbol once per state/DPI change. UpdateLayeredWindow
// takes premultiplied BGRA. Moving the caret only moves the window.
static uint32_t pixel(int x, int y, int n, const Style& style) {
    unsigned a{}, r{}, g{}, b{};
    for (int sy = 0; sy < 4; ++sy)
        for (int sx = 0; sx < 4; ++sx) {
            double u = 2 * (x + (sx + 0.5) / 4) / n - 1;
            double v = 2 * (y + (sy + 0.5) / 4) / n - 1;
            double d = std::hypot(u, v);
            if (style.shape == Shape::triangle)
                d = std::max(1.12 * v, std::abs(u) * 1.70 - 0.85 * v + 0.15);
            if (style.shape == Shape::square)
                d = std::max(std::abs(u), std::abs(v));
            if (d > 0.97 || (style.shape == Shape::ring && d < 0.34))
                continue;
            unsigned color = d > 0.79 ? 0x182337 : style.rgb;
            a += 255;
            r += color >> 16;
            g += (color >> 8) & 255;
            b += color & 255;
        }
    return ((a / 16) << 24) | ((r / 16) << 16) | ((g / 16) << 8) | (b / 16);
}

static void drawLabel(HDC dc, uint32_t* data, SIZE dim, Mode mode, const Style& style, int pixels) {
    std::fill_n(data, dim.cx * dim.cy, style.rgb);
    HFONT font =
        CreateFontW(-pixels, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                    CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    auto old = SelectObject(dc, font);
    auto c = style.rgb;
    auto brightness = (c >> 16) * 30 + ((c >> 8) & 255) * 59 + (c & 255) * 11;
    SetTextColor(dc, brightness > 15000 ? RGB(20, 33, 50) : RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    RECT box{0, 0, dim.cx, dim.cy};
    DrawTextW(dc,
              mode == Mode::chinese   ? L"中"
              : mode == Mode::english ? L"En"
                                      : L"A",
              -1, &box, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    GdiFlush();
    SelectObject(dc, old);
    DeleteObject(font);
    // GDI leaves the alpha channel undefined. Restore opacity and round the badge.
    int radius = std::max(2, pixels / 4);
    for (int y = 0; y < dim.cy; ++y)
        for (int x = 0; x < dim.cx; ++x) {
            int dx = std::max(0, radius - 1 - std::min<int>(x, dim.cx - 1 - x));
            int dy = std::max(0, radius - 1 - std::min<int>(y, dim.cy - 1 - y));
            auto& p = data[y * dim.cx + x];
            p = dx * dx + dy * dy >= radius * radius ? 0 : p | 0xff000000;
        }
}

// Average each destination footprint in premultiplied BGRA to preserve transparent edges.
static void drawCustom(uint32_t* dest, int size, const std::string& image) {
    auto nibble = [](char c) { return c <= '9' ? c - '0' : (c | 32) - 'a' + 10; };
    auto byte = [&](int i) { return nibble(image[i]) * 16 + nibble(image[i + 1]); };
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            unsigned r = 0, g = 0, b = 0, a = 0, count = 0;
            int top = y * iconSide / size, left = x * iconSide / size;
            for (int j = top; j < std::max(top + 1, (y + 1) * iconSide / size); ++j)
                for (int i = left; i < std::max(left + 1, (x + 1) * iconSide / size); ++i) {
                    int offset = (j * iconSide + i) * 8;
                    unsigned alpha = byte(offset + 6);
                    a += alpha;
                    r += byte(offset) * alpha;
                    g += byte(offset + 2) * alpha;
                    b += byte(offset + 4) * alpha;
                    ++count;
                }
            dest[y * size + x] =
                (a / count << 24) | (r / (255 * count) << 16) | (g / (255 * count) << 8) | b / (255 * count);
        }
}

bool Marker::paint(Mode mode, const Style& next, POINT at, SIZE dimensions, int pixels) {
    BITMAPINFO bmi{};
    bmi.bmiHeader = {sizeof(BITMAPINFOHEADER), dimensions.cx, -dimensions.cy, 1, 32, BI_RGB};
    void* data{};
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc)
        return false;
    HBITMAP dib = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, &data, nullptr, 0);
    if (!dib) {
        DeleteDC(dc);
        return false;
    }
    auto old = SelectObject(dc, dib);
    if (next.shape == Shape::custom && next.image.size() == iconLength)
        drawCustom(static_cast<uint32_t*>(data), pixels, next.image);
    else if (next.shape == Shape::text)
        drawLabel(dc, static_cast<uint32_t*>(data), dimensions, mode, next, pixels);
    else
        for (int y = 0; y < pixels; ++y)
            for (int x = 0; x < pixels; ++x)
                static_cast<uint32_t*>(data)[y * pixels + x] = pixel(x, y, pixels, next);
    POINT origin{};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    BOOL ok = UpdateLayeredWindow(window, nullptr, &at, &dimensions, dc, &origin, 0, &blend, ULW_ALPHA);
    SelectObject(dc, old);
    DeleteObject(dib);
    DeleteDC(dc);
    return ok != FALSE;
}

void Marker::show(Location loc, Mode mode, HWND focus, const Preferences& prefs) {
    if (!loc || mode == Mode::unknown)
        return hide();
    auto monitor = MonitorFromRect(&loc.box, MONITOR_DEFAULTTONULL);
    MONITORINFO info{sizeof(info)};
    if (!monitor || !GetMonitorInfoW(monitor, &info))
        return hide();
    UINT dpi = 96, dy = 96;
    GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpi, &dy);
    const auto& next = prefs.style(mode);
    int pixels = MulDiv(prefs.size, dpi, 96);
    SIZE dimensions{pixels, pixels};
    if (next.shape == Shape::text) {
        pixels = MulDiv(std::max(11, prefs.size), dpi, 96);
        dimensions = {pixels + MulDiv(mode == Mode::english ? 10 : 6, dpi, 96), pixels + MulDiv(5, dpi, 96)};
    }
    RECT work = info.rcWork, bounds{}, clip{};
    if (GetWindowRect(focus, &bounds) && IntersectRect(&clip, &bounds, &work) &&
        clip.bottom - clip.top >= dimensions.cy * 2 + loc.box.bottom - loc.box.top)
        work = clip;
    if (lastFocus != focus) {
        lastFocus = focus;
        search = processNamed(focus, L"SearchHost.exe") || processNamed(focus, L"SearchApp.exe");
    }
    int gap = MulDiv(prefs.gap, dpi, 96);
    auto at = positionMarker(loc.box, work, dimensions, gap, prefs.side);
    // The shell can composite its flyout over ordinary topmost windows.
    if (search && GetWindowRect(GetAncestor(focus, GA_ROOT), &bounds))
        at = searchMarker(loc.box, bounds, info.rcWork, dimensions, std::max(gap, MulDiv(4, dpi, 96)));
    if (shown != mode || pixels != size || style != next || dpi != lastDpi) {
        if (!paint(mode, next, at, dimensions, pixels))
            return hide();
    } else if (at.x == position.x && at.y == position.y)
        return;
    SetWindowPos(window, HWND_TOPMOST, at.x, at.y, dimensions.cx, dimensions.cy,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
    shown = mode;
    if (style != next)
        style = next;
    size = pixels;
    lastDpi = dpi;
    position = at;
}
} // namespace xc
