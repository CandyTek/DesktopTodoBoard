#pragma once
#include "labels.h"
#include <filesystem>

struct Theme {
    // RGB values use the same byte order as #RRGGBB and GDI+.
    DWORD background = 0x0c1018, foreground = 0xfafbff, accent = 0x77e6c3;
    int font = 26, opacity = 190;
    static constexpr int minFont = 14, maxFont = 36;
    static COLORREF colorRef(DWORD rgb) { return RGB(rgb >> 16, rgb >> 8, rgb); }
};

struct Preferences {
    Theme theme;
    Language language = Language::system;
    LPCWSTR tr(const label::Text &text) const { return text.get(language); }
    void loadPreferences(const std::filesystem::path &ini);
    bool savePreferences(const std::filesystem::path &ini) const;
};

std::filesystem::path startupShortcut();
bool setStartup(const std::filesystem::path &shortcut, bool enabled, const std::filesystem::path &customData);
