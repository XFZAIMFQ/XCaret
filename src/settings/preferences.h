#pragma once
#include "tracking/tracking.h"
#include <array>
#include <filesystem>
#include <string_view>
#include <cstdint>

namespace xc {
enum class Shape { dot, ring, triangle, square, text, custom };
enum class Side { above, below, left, right };
enum class Timing { always, chinese, onChange };
enum class Language { system, chinese, english };
inline bool chineseUI(Language language, LANGID system = GetUserDefaultUILanguage()) {
    return language == Language::system ? PRIMARYLANGID(system) == LANG_CHINESE
                                        : language == Language::chinese;
}

enum class Theme { system, light, dark };

constexpr int iconSide = 48;
constexpr size_t iconLength = iconSide * iconSide * 8;
struct Style {
    Shape shape;
    uint32_t rgb;
    std::string image{}; // 48 x 48 RGBA, hex encoded
    bool operator==(const Style&) const = default;
};

struct Preferences {
    bool enabled = true;
    int size = 7;
    int gap = 1;
    Side side = Side::above;
    Timing when = Timing::always;
    Language language = Language::system;
    Theme theme = Theme::system;
    bool lightEditor = false;
    std::array<Style, 3> styles{
        {{Shape::dot, 0x16D5B1}, {Shape::ring, 0xCCD6E3}, {Shape::triangle, 0xFFB02E}}};
    const Style& style(Mode mode) const;
    bool set(std::string_view field);
    std::string serialize() const;
    bool operator==(const Preferences&) const = default;
};

struct Visibility {
    Mode previous = Mode::unknown;
    ULONGLONG changedAt{};
    Mode visible(Mode mode, const Preferences& prefs, ULONGLONG now);
};

std::filesystem::path dataDirectory();
Preferences loadPreferences(const std::filesystem::path& file);
bool savePreferences(const std::filesystem::path& file, const Preferences& prefs);
struct ConfigPaths {
    std::filesystem::path appData, portable;
    std::string_view exportTo(const std::filesystem::path& file, const Preferences& prefs) const;
    bool usesPortable() const;
    bool switchTo(bool local, const Preferences& prefs) const;
};
ConfigPaths configPaths();
bool startsAtLogin();
bool setStartsAtLogin(bool enabled);
POINT positionMarker(RECT caret, RECT work, SIZE marker, int gap, Side side);
POINT searchMarker(RECT caret, RECT panel, RECT work, SIZE size, int gap);
} // namespace xc
