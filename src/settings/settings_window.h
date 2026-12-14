#pragma once
#include "preferences.h"
#include <functional>
#include <memory>

namespace xc {
class SettingsWindow {
    struct Impl;
    std::shared_ptr<Impl> instance;

  public:
    ~SettingsWindow();
    using OnChange = std::function<void(std::string_view)>;
    void open(const std::filesystem::path& data, bool chinese, OnChange onChange);
    void sync(const Preferences& prefs, std::string_view status, bool canUndo, bool portable);
    bool owns(HWND top) const;
    HWND handle() const;
};
} // namespace xc
