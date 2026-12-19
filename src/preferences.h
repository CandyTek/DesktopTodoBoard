#pragma once
#include "docking.h"
#include "labels.h"
#include "store.h"
#include <commctrl.h>
#include <filesystem>

struct Theme {
    // RGB values use the same byte order as #RRGGBB and GDI+.
    DWORD background = 0x0c1018, foreground = 0xfafbff, accent = 0x77e6c3;
    int font = 26, opacity = 190;
    static constexpr int minFont = 14, maxFont = 36;
    static COLORREF colorRef(DWORD rgb) { return RGB(rgb >> 16, rgb >> 8, rgb); }
};

struct WindowModes {
    bool alwaysOnTop = false, clickThrough = false, edgeMode = false;
    DockEdge edge = DockEdge::none;
    DockRange range;
};

struct Preferences {
    Theme theme;
    WindowModes modes;
    Language language = Language::system;
    static constexpr int defaultCollapsed = 1 << int(Group::completed);
    int collapsed = defaultCollapsed;
    bool folded(Group group) const { return (collapsed & (1 << int(group))) != 0; }
    void toggleFold(Group group) { collapsed ^= 1 << int(group); }
    WORD quickKey = 0; // HKM_GETHOTKEY format
    bool quickEnabled = false;
    static constexpr WORD defaultRaiseKey = MAKEWORD('T', HOTKEYF_CONTROL | HOTKEYF_ALT);
    WORD raiseKey = defaultRaiseKey;
    bool raiseEnabled = true;
    LPCWSTR tr(const label::Text &text) const { return text.get(language); }
    void loadPreferences(const std::filesystem::path &ini);
    bool savePreferences(const std::filesystem::path &ini) const;
};

std::filesystem::path startupShortcut();
bool setStartup(const std::filesystem::path &shortcut, bool enabled, const std::filesystem::path &customData);
