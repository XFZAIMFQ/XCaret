#include "preferences.h"
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <fstream>
#include <shlobj.h>

namespace xc {
namespace {
constexpr std::array shapes{"dot", "ring", "triangle", "square", "text", "custom"};
constexpr std::array sides{"above", "below", "left", "right"};
constexpr std::array timings{"always", "chinese", "switch"};
constexpr std::array languages{"system", "zh-CN", "en"};
constexpr std::array themes{"system", "light", "dark"};

template <typename T, size_t N>
bool parseChoice(std::string_view value, const std::array<const char*, N>& options, T& out) {
    const auto it = std::find(options.begin(), options.end(), value);
    if (it == options.end())
        return false;
    out = static_cast<T>(it - options.begin());
    return true;
}

bool parseFlag(std::string_view value, bool& out) {
    if (value != "0" && value != "1")
        return false;
    out = value == "1";
    return true;
}
bool parseInt(std::string_view s, int lo, int hi, int& out) {
    int n{};
    auto end = s.data() + s.size();
    auto result = std::from_chars(s.data(), end, n);
    if (result.ec != std::errc{} || result.ptr != end || n < lo || n > hi)
        return false;
    out = n;
    return true;
}

constexpr wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
std::wstring launchCommand() {
    wchar_t exe[32768]{};
    auto length = GetModuleFileNameW(nullptr, exe, 32768);
    if (!length || length >= 32768)
        return {};
    return L"\"" + std::wstring(exe) + L"\" --startup";
}
} // namespace

const Style& Preferences::style(Mode mode) const {
    return styles[mode == Mode::caps ? 2 : mode == Mode::english ? 1 : 0];
}

bool Preferences::set(std::string_view field) {
    auto split = field.find('=');
    if (split == std::string_view::npos || field.size() > iconLength + 7)
        return false;
    auto key = field.substr(0, split), value = field.substr(split + 1);
    if (key == "enabled")
        return parseFlag(value, enabled);
    if (key == "light")
        return parseFlag(value, lightEditor);
    if (key == "size")
        return parseInt(value, 4, 16, size);
    if (key == "gap")
        return parseInt(value, 0, 10, gap);
    if (key == "side")
        return parseChoice(value, sides, side);
    if (key == "when")
        return parseChoice(value, timings, when);
    if (key == "language")
        return parseChoice(value, languages, language);
    if (key == "theme")
        return parseChoice(value, themes, theme);
    if (key.size() != 6 || key.back() < '0' || key.back() > '2')
        return false;
    auto& entry = styles[key.back() - '0'];
    if (key.starts_with("image")) {
        if (value.size() != iconLength ||
            value.find_first_not_of("0123456789abcdefABCDEF") != std::string_view::npos)
            return false;
        bool visible = false;
        for (size_t i = 6; i < value.size(); i += 8)
            if (value.substr(i, 2) != "00") {
                visible = true;
                break;
            }
        if (!visible)
            return false;
        entry.image = value;
        entry.shape = Shape::custom;
        return true;
    }
    if (key.starts_with("shape") && (value != "custom" || !entry.image.empty()))
        return parseChoice(value, shapes, entry.shape);
    if (key.starts_with("color") && value.size() == 7 && value.front() == '#') {
        uint32_t rgb{};
        auto end = value.data() + value.size();
        auto result = std::from_chars(value.data() + 1, end, rgb, 16);
        if (result.ec != std::errc{} || result.ptr != end)
            return false;
        entry.rgb = rgb;
        return true;
    }
    return false;
}

std::string Preferences::serialize() const {
    std::string result =
        "version=1\nenabled=" + std::to_string(enabled) + "\nsize=" + std::to_string(size) +
        "\ngap=" + std::to_string(gap) + "\nside=" + sides[static_cast<int>(side)] +
        "\nwhen=" + timings[static_cast<int>(when)] + "\nlanguage=" + languages[static_cast<int>(language)] +
        "\ntheme=" + themes[static_cast<int>(theme)] + "\nlight=" + std::to_string(lightEditor) + "\n";
    for (size_t i = 0; i < styles.size(); ++i) {
        char hex[8]{};
        std::snprintf(hex, sizeof(hex), "#%06X", styles[i].rgb);
        if (!styles[i].image.empty())
            result += "image" + std::to_string(i) + "=" + styles[i].image + "\n";
        result += "shape" + std::to_string(i) + "=" + shapes[static_cast<int>(styles[i].shape)] + "\n";
        result += "color" + std::to_string(i) + "=" + hex + "\n";
    }
    return result;
}

Mode Visibility::visible(Mode mode, const Preferences& prefs, ULONGLONG now) {
    if (mode == Mode::unknown || !prefs.enabled)
        return Mode::unknown;
    if (mode != previous) {
        changedAt = now;
        previous = mode;
    }
    if (prefs.when == Timing::chinese && mode != Mode::chinese)
        return Mode::unknown;
    if (prefs.when == Timing::onChange && now - changedAt >= 1000)
        return Mode::unknown;
    return mode;
}

std::filesystem::path dataDirectory() {
    PWSTR path{};
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path)))
        return {};
    std::filesystem::path root(path);
    CoTaskMemFree(path);
    return root / L"XCaret";
}

Preferences loadPreferences(const std::filesystem::path& file) {
    Preferences prefs;
    std::error_code ec;
    if (std::filesystem::file_size(file, ec) > 65536 || ec)
        return prefs;
    std::ifstream in(file);
    std::string line;
    if (!std::getline(in, line) || line != "version=1")
        return prefs;
    while (std::getline(in, line))
        prefs.set(line);
    return prefs;
}

bool savePreferences(const std::filesystem::path& file, const Preferences& prefs) {
    if (file.empty())
        return false;
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec)
        return false;
    wchar_t name[MAX_PATH]{};
    if (file.parent_path().native().size() > MAX_PATH - 14 ||
        !GetTempFileNameW(file.parent_path().c_str(), L"xct", 0, name))
        return false;
    std::filesystem::path temp(name);
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << prefs.serialize();
    out.close();
    if (!out ||
        !MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::filesystem::remove(temp, ec);
        return false;
    }
    return true;
}

ConfigPaths configPaths() {
    wchar_t exe[32768]{};
    const auto n = GetModuleFileNameW(nullptr, exe, 32768);
    auto root = dataDirectory();
    return {root.empty() ? std::filesystem::path{} : root / L"settings.ini",
            n && n < 32768 ? std::filesystem::path(exe).parent_path() / L"XCaret.ini"
                           : std::filesystem::path{}};
}
std::string_view ConfigPaths::exportTo(const std::filesystem::path& file, const Preferences& prefs) const {
    auto reserved = [&](const auto& path) {
        std::error_code ec;
        return !_wcsicmp(file.lexically_normal().c_str(), path.c_str()) ||
               std::filesystem::equivalent(file, path, ec);
    };
    if (_wcsicmp(file.extension().c_str(), L".ini") || reserved(portable) || reserved(appData))
        return "reserved";
    return savePreferences(file, prefs) ? "exported" : "exportError";
}

bool ConfigPaths::usesPortable() const {
    std::error_code ec;
    return std::filesystem::is_regular_file(portable, ec);
}
bool ConfigPaths::switchTo(bool local, const Preferences& prefs) const {
    if (local)
        return savePreferences(portable, prefs);
    if (!savePreferences(appData, prefs))
        return false;
    if (!usesPortable())
        return true;
    // The portable file itself selects portable mode, even on a different PC.
    auto backup = portable;
    backup += L".bak";
    return MoveFileExW(portable.c_str(), backup.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
}

bool startsAtLogin() {
    wchar_t value[32768]{};
    DWORD bytes = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, runKey, L"XCaret", RRF_RT_REG_SZ, nullptr, value, &bytes) ==
               ERROR_SUCCESS &&
           _wcsicmp(value, launchCommand().c_str()) == 0;
}

bool setStartsAtLogin(bool enabled) {
    if (startsAtLogin() == enabled)
        return true;
    if (!enabled)
        return RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, L"XCaret") == ERROR_SUCCESS;
    const auto cmd = launchCommand();
    if (cmd.empty() || cmd.size() >= 260)
        return false;
    return RegSetKeyValueW(HKEY_CURRENT_USER, runKey, L"XCaret", REG_SZ, cmd.c_str(),
                           static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

POINT searchMarker(RECT caret, RECT panel, RECT work, SIZE size, int gap) {
    RECT edge{caret.left, panel.top, caret.left + 1, panel.bottom};
    if (panel.top - size.cy - gap >= work.top || panel.bottom + gap + size.cy <= work.bottom)
        return positionMarker(edge, work, size, gap, Side::above);
    // A tall search flyout can leave room only on the sides.
    LONG x = panel.right + gap + size.cx <= work.right ? panel.right + gap : panel.left - gap - size.cx;
    return {std::clamp(x, work.left, std::max(work.left, work.right - size.cx)),
            std::clamp(caret.top, work.top, std::max(work.top, work.bottom - size.cy))};
}

POINT positionMarker(RECT caret, RECT work, SIZE marker, int gap, Side side) {
    LONG x = caret.left - marker.cx / 2;
    LONG y = caret.top + (caret.bottom - caret.top - marker.cy) / 2;
    LONG above = caret.top - marker.cy - gap, below = caret.bottom + gap;
    LONG left = caret.left - marker.cx - gap, right = caret.left + 1 + gap;
    switch (side) {
    case Side::above:
        y = above < work.top ? below : above;
        break;
    case Side::below:
        y = below + marker.cy > work.bottom ? above : below;
        break;
    case Side::left:
        x = left < work.left ? right : left;
        break;
    case Side::right:
        x = right + marker.cx > work.right ? left : right;
        break;
    }
    return {std::clamp(x, work.left, std::max(work.left, work.right - marker.cx)),
            std::clamp(y, work.top, std::max(work.top, work.bottom - marker.cy))};
}
} // namespace xc
