#include "tracking/tracking.h"
#include "tracking/automation.h"
#include "tracking/blink.h"
#include "tracking/java.h"
#include "settings/preferences.h"
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <string_view>
using namespace xc;

static void check(bool ok, const char* label) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", label);
        std::exit(1);
    }
}

static void modes() {
    check(Reading{}.mode() == Mode::unknown, "missing target");
    check(Reading{0x409}.mode() == Mode::english, "US keyboard");
    check(Reading{0x804, 1, 1}.mode() == Mode::chinese, "Palm Chinese");
    check(Reading{0x804, 0, 0, false, true}.mode() == Mode::english, "Palm English");
    check(Reading{0x804, 0, 0}.mode() == Mode::unknown, "ambiguous IME");
    check(Reading{0x804, 1, 0}.mode() == Mode::english, "alphanumeric");
    check(Reading{0x804, 1, 9}.mode() == Mode::chinese, "native bit plus full shape");
    check(Reading{0x804, 1, -1}.mode() == Mode::unknown, "timeout");
    check(Reading{0x804, 1, 1, true}.mode() == Mode::caps, "caps override");
    check(Reading{0x411, 1, 1}.mode() == Mode::unknown, "unsupported language");
}

static void geometry() {
    auto swing = javaCaretBox({596, 373}, 18, {0, 0, 3840, 2160}, 144);
    check(swing.left == 894 && swing.top == 560 && swing.bottom == 587, "CubeMX at 150 percent");
    auto secondary = javaCaretBox({-1800, 0}, 18, {-1920, -100, 0, 980}, 144);
    check(secondary.left == -1740 && secondary.top == 50, "scale relative to Java display origin");
    RECT serial = textViewport({1237, 410, 1237, 410}, {1660, 1581, 3497, 1731}, {1226, 410, 3709, 1777});
    check(usable({1703, 1590, 1704, 1619}, serial), "SerialDebug hidden input site");
    auto empty = serialStart(serial, 144);
    check(empty && empty.box.left == 1677 && empty.box.top == 1590, "empty SerialDebug at 150 percent");
    check(!serialStart({0, 0, 8, 8}, 96), "reject clipped SerialDebug field");
    RECT site{1455, 523, 1455, 523}, pane{1455, 583, 3185, 1447}, frameRect{1444, 522, 3196, 1458};
    auto viewport = textViewport(site, pane, frameRect);
    check(usable({1600, 600, 1601, 628}, viewport), "zero-sized Terminal input site");
    check(!usable({1600, 540, 1601, 568}, viewport), "exclude Terminal title bar");
    auto outsideFrame = textViewport(site, {-100, 0, 100, 200}, frameRect);
    check(IsRectEmpty(&outsideFrame), "reject stale UIA bounds");
    auto normal = textViewport(pane, {}, {});
    check(EqualRect(&normal, &pane), "retain normal focus geometry");
    std::vector<uint32_t> frame(200 * 100, 0xffffff);
    for (int y = 23; y < 51; ++y)
        for (int x = 60; x < 62; ++x)
            frame[y * 200 + x] = 0x222222;
    auto lines = stems(frame.data(), 200, 100, 144);
    check(lines.size() == 1 && lines[0].left == 60 && lines[0].top == 23, "detect thin stroke");
    BlinkTracker blink;
    check(!blink.update(lines, 0) && !blink.update(lines, 500), "static strokes ignored");
    check(!blink.update({}, 990) && blink.update(lines, 1490), "blink confirmed");
    check(blink.update({}, 1990).box.bottom == 51 && !blink.update({}, 3400), "blink expires");
    check(!blink.update({}, 3500), "never draw from cached coordinates alone");
    lines.front().bottom = 37;
    check(blink.update(lines, 3600).box.bottom == 37, "immediate reacquisition with placeholder");
    blink.candidates.clear();
    check(!blink.update(lines, 124000), "expire learned position");
    RECT panel{0, 765, 1287, 2100}, work{0, 0, 3840, 2100};
    auto outside = searchMarker({134, 818, 135, 846}, panel, work, {12, 12}, 6);
    check(outside.x == 128 && outside.y == 747, "search marker above shell panel");
    check(searchMarker({207, 819, 208, 846}, panel, work, {12, 12}, 6).x == 201, "search follows typing");
    check(searchMarker({40, 30, 41, 50}, {0, 0, 500, 900}, work, {12, 12}, 6).y == 906, "search below panel");
    check(searchMarker({40, 30, 41, 50}, {0, 0, 500, 2100}, work, {12, 12}, 6).x == 506,
          "search beside panel");
    RECT screen{-1920, -100, 0, 980};
    check(usable({-1920, -99, -1920, -80}, screen), "thin caret on left display");
    check(!usable({-80, -110, -80, -80}, screen), "above visible area");
    check(!usable({-30, 10, -29, 10}, screen), "zero height");
    check(!usable({0, 10, 1, 30}, screen), "right edge");
    auto above = positionMarker({-500, 60, -499, 80}, screen, {10, 10}, 2, Side::above);
    check(above.x == -505 && above.y == 48, "normal offset");
    auto below = positionMarker({-1920, -100, -1919, -78}, screen, {11, 11}, 2, Side::above);
    check(below.x == -1920 && below.y == -76, "flip and clamp");
    check(positionMarker({-1, 5, 0, 25}, screen, {10, 10}, 1, Side::above).x == -10, "clamp right");
    check(positionMarker({-500, 957, -499, 977}, screen, {24, 16}, 4, Side::below).y == 937,
          "flip at bottom");
    auto left = positionMarker({-2, 30, -1, 50}, screen, {24, 16}, 2, Side::right);
    check(left.x == -28 && left.y == 32, "text badge flip at right");
    check(positionMarker({-1920, 5, -1919, 25}, screen, {12, 12}, 2, Side::left).x == -1917, "flip at left");
}

static void preferences() {
    Preferences p;
    for (auto field : {"color0=#AabbCc", "shape0=text", "shape1=square", "color2=#0000FF", "size=16",
                       "side=right", "when=switch", "gap=0", "theme=dark", "light=1", "enabled=0"})
        check(p.set(field), "apply preference");
    check(p.style(Mode::chinese) == Style{Shape::text, 0xAABBCC}, "Chinese text badge");
    check(p.style(Mode::english) == Style{Shape::square, 0xCCD6E3}, "independent English style");
    check(p.style(Mode::caps) == Style{Shape::triangle, 255}, "caps color");
    std::string pixels(iconLength, '0');
    check(!p.set("image0=" + pixels) && !p.set("shape0=custom"), "reject transparent or missing icon");
    pixels.replace(0, 8, "ffeeaa80");
    check(p.set("image1=" + pixels) && p.styles[1].shape == Shape::custom, "custom icon");
    check(!p.set("image1=" + pixels + "0") && !p.set("image2=123"), "invalid image length");
    check(p.set("shape1=ring") && p.set("shape1=custom"), "reuse custom icon");
    auto before = p;
    for (auto invalid :
         {"color0=#FFZZFF", "color1=#fff", "color3=#001122", "shape2=none", "size=17", "size=3", "gap=-1",
          "gap=11", "gap=4a", "enabled=true", "side=auto", "startup=1", "when="})
        check(!p.set(invalid) && p == before, "reject invalid preference");

    auto file = std::filesystem::current_path() /
                ("preferences-test-" + std::to_string(GetCurrentProcessId()) + ".ini");
    check(savePreferences(file, p) && loadPreferences(file) == p, "settings round trip");
    check(savePreferences(file, {}) && loadPreferences(file) == Preferences{}, "replace settings");
    std::ofstream(file) << "version=1\nsize=200\nshape0=square\n";
    auto recovered = loadPreferences(file);
    check(recovered.size == 7 && recovered.styles[0].shape == Shape::square, "ignore invalid line");
    std::ofstream(file) << "version=99\nenabled=0\n";
    check(loadPreferences(file) == Preferences{}, "unknown version");
    ConfigPaths paths{file, file.wstring() + L".portable"};
    std::filesystem::path backup = file.wstring() + L".backup.ini";
    check(paths.exportTo(file, p) == "reserved" && paths.exportTo(file.wstring() + L".txt", p) == "reserved",
          "reject reserved paths");
    check(paths.exportTo(backup, p) == "exported" && loadPreferences(backup) == p,
          "export includes custom artwork");
    check(paths.exportTo(file / L"blocked.ini", p) == "exportError", "reject unwritable export");
    std::filesystem::remove(backup);
    check(!paths.usesPortable() && paths.switchTo(true, p) && paths.usesPortable(), "enter portable mode");
    check(loadPreferences(paths.portable) == p, "portable startup");
    check(paths.switchTo(false, p) && !paths.usesPortable() && loadPreferences(file) == p, "restore appdata");
    check(!ConfigPaths{file, file / L"blocked"}.switchTo(true, p), "unwritable destination");
    std::filesystem::remove(paths.portable.wstring() + L".bak");
    std::filesystem::remove(file);

    Visibility v;
    check(v.visible(Mode::english, p, 10) == Mode::unknown, "pause");
    p.enabled = true;
    check(v.visible(Mode::english, p, 20) == Mode::english, "first observation");
    check(v.visible(Mode::english, p, 1019) == Mode::english, "still visible");
    check(v.visible(Mode::english, p, 1020) == Mode::unknown, "expire after one second");
    check(v.visible(Mode::unknown, p, 1100) == Mode::unknown, "no target");
    check(v.visible(Mode::english, p, 1200) == Mode::unknown, "no repeat after dropout");
    check(v.visible(Mode::caps, p, 1300) == Mode::caps, "new mode");
    p.when = Timing::chinese;
    check(v.visible(Mode::caps, p, 1350) == Mode::unknown, "Chinese only hides caps");
    check(v.visible(Mode::chinese, p, 1400) == Mode::chinese, "Chinese only");
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    std::string_view group = argv[1];
    if (group == "modes")
        modes();
    else if (group == "geometry")
        geometry();
    else if (group == "preferences")
        preferences();
    else
        return 2;
}
