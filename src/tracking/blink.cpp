#include "blink.h"
#include <algorithm>
#include <cstdlib>

namespace xc {
// Find narrow, nearly uniform vertical strokes against a flat background.
// Only geometry survives the current sample.
std::vector<RECT> stems(const uint32_t* pixels, int width, int height, int dpi) {
    std::vector<RECT> out;
    int minH = MulDiv(9, dpi, 96), maxH = MulDiv(38, dpi, 96);
    int maxW = std::max(2, MulDiv(3, dpi, 96));
    auto light = [](uint32_t p) { return int(((p >> 16 & 255) * 3 + (p >> 8 & 255) * 6 + (p & 255)) / 10); };
    for (int y = 1; y + minH < height; ++y) {
        auto row = pixels + y * width;
        for (int x = 2; x + maxW + 2 < width; ++x) {
            auto p = row + x;
            int ink = light(*p), paper = light(p[-1]);
            if (std::abs(ink - paper) < 48 || std::abs(light(p[-width]) - ink) < 20)
                continue;
            int w = 1;
            while (w <= maxW && std::abs(light(p[w]) - paper) > 20)
                ++w;
            if (w > maxW)
                continue;
            int h = 0;
            for (; h <= maxH && y + h < height; ++h) {
                auto q = p + h * width;
                if (std::abs(light(q[0]) - ink) > 20 || std::abs(light(q[-1]) - paper) > 20 ||
                    std::abs(light(q[w]) - paper) > 20)
                    break;
            }
            if (h >= minH && h <= maxH)
                out.push_back({x, y, x + w, y + h});
            if (out.size() > 128)
                return {};
        }
    }
    return out;
}

Location BlinkTracker::update(const std::vector<RECT>& lines, ULONGLONG now) {
    // Placeholder text can shorten the detected stroke while its origin stays fixed.
    auto same = [](const RECT& a, const RECT& b) { return a.left == b.left && a.top == b.top; };
    Location result;
    int matches = 0;
    for (auto& item : candidates) {
        auto found =
            std::find_if(lines.begin(), lines.end(), [&](const RECT& r) { return same(r, item.box); });
        bool visible = found != lines.end();
        if (visible)
            item.box = *found;
        auto age = now - item.changed;
        if (visible != item.present) {
            item.transitions = age > 1200 ? 1 : age < 180 ? 0 : item.transitions + 1;
            item.present = visible;
            item.changed = now;
        }
    }
    std::erase_if(candidates, [&](auto& item) { return !item.present && now - item.changed > 1200; });
    for (auto& line : lines) {
        if (!std::any_of(candidates.begin(), candidates.end(),
                         [&](auto& item) { return same(item.box, line); })) {
            // Reuse only a previously confirmed origin that is actually visible again.
            bool known =
                confirmed.bottom > confirmed.top && now - confirmedAt < 120000 && same(line, confirmed);
            candidates.push_back({line, true, now, known ? 2u : 0u});
        }
    }
    for (auto& item : candidates) {
        if (item.transitions >= 2 && now - item.changed <= 1200) {
            result = {item.box, L"WeixinBlink"};
            ++matches;
        }
    }
    if (matches != 1)
        return {};
    confirmed = result.box;
    confirmedAt = now;
    return result;
}

Location weixinCaret(Target t) {
    thread_local HWND previous{};
    thread_local DWORD pid{};
    thread_local int lastDpi{};
    thread_local bool supported{};
    thread_local RECT last{};
    thread_local BlinkTracker tracker;
    thread_local ULONGLONG sampled{};
    thread_local Location answer;
    if (t.focus != previous || t.pid != pid) {
        wchar_t cls[96]{};
        GetClassNameW(t.focus, cls, 96);
        supported = t.focus == t.top && !wcsncmp(cls, L"Qt", 2) && wcsstr(cls, L"QWindowIcon") &&
                    processNamed(t.focus, L"Weixin.exe");
        previous = t.focus;
        pid = t.pid;
        sampled = 0;
    }
    if (!supported || foreground() != t)
        return {};
    RECT area{};
    int dpi = GetDpiForWindow(t.focus);
    if (!dpi || !GetClientRect(t.focus, &area) || area.right < MulDiv(400, dpi, 96) ||
        area.bottom < MulDiv(340, dpi, 96))
        return {};
    MapWindowPoints(t.focus, nullptr, reinterpret_cast<POINT*>(&area), 2);
    area.top = std::max(area.top + (area.bottom - area.top) * 3 / 5, area.bottom - MulDiv(290, dpi, 96));
    area.bottom -= MulDiv(20, dpi, 96);
    int width = area.right - area.left, height = area.bottom - area.top;
    if (width <= 0 || height <= 0 || width > 8192 || height > 1400)
        return {};
    auto now = GetTickCount64();
    if (!sampled || dpi != lastDpi || !EqualRect(&area, &last)) {
        tracker = {};
        lastDpi = dpi;
        last = area;
    } else if (now - sampled > 420) {
        tracker.candidates.clear();
    } else if (now - sampled < 115)
        return answer;
    sampled = now;
    answer = {};
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB};
    HDC screen = GetDC(nullptr);
    if (!screen)
        return {};
    auto dc = CreateCompatibleDC(screen);
    void* bits{};
    auto bitmap = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (dc && bitmap) {
        auto old = SelectObject(dc, bitmap);
        if (BitBlt(dc, 0, 0, width, height, screen, area.left, area.top, SRCCOPY) && GdiFlush()) {
            auto lines = stems(static_cast<const uint32_t*>(bits), width, height, dpi);
            answer = tracker.update(lines, now);
            if (answer) {
                OffsetRect(&answer.box, area.left, area.top);
                POINT point{answer.box.left, answer.box.top};
                if (GetAncestor(WindowFromPoint(point), GA_ROOT) != t.top || foreground() != t)
                    answer = {};
            }
        }
        SelectObject(dc, old);
    }
    if (bitmap)
        DeleteObject(bitmap);
    if (dc)
        DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    return answer;
}
} // namespace xc
