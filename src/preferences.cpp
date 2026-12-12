#include "preferences.h"
#include <shlobj.h>
#include <wrl/client.h>
#include <algorithm>
#include <string>

using namespace std::filesystem;

void Preferences::loadPreferences(const path &ini) {
    auto get = [&](LPCWSTR key, int fallback) {
        return int(GetPrivateProfileIntW(L"Panel", key, fallback, ini.c_str()));
    };
    auto color = [&](LPCWSTR key, DWORD fallback) {
        int rgb = get(key, fallback);
        return rgb < 0 || rgb > 0xffffff ? fallback : DWORD(rgb);
    };
    Theme defaults;
    theme.background = color(L"Background", defaults.background);
    theme.foreground = color(L"Foreground", defaults.foreground);
    theme.accent = color(L"Accent", defaults.accent);
    theme.font = std::clamp(get(L"Font", defaults.font), Theme::minFont, Theme::maxFont);
    // A zero-alpha pixel passes mouse clicks through a layered window.
    theme.opacity = std::clamp(get(L"Opacity", defaults.opacity), 1, 255);
    int value = get(L"Language", 0);
    language = value >= 0 && value <= int(Language::english) ? Language(value) : Language::system;
    collapsed = get(L"Collapsed", defaultCollapsed);
    if (collapsed < 0 || collapsed >= (1 << std::size(groups))) collapsed = defaultCollapsed;
    int key = get(L"QuickKey", 0);
    quickKey = key > 0 && key <= 0xffff ? WORD(key) : 0;
    quickEnabled = quickKey && get(L"QuickEnabled", 0) != 0;
}

bool Preferences::savePreferences(const path &ini) const {
    auto put = [&](LPCWSTR key, int n) {
        return WritePrivateProfileStringW(L"Panel", key, std::to_wstring(n).c_str(), ini.c_str());
    };
    return put(L"Background", theme.background) && put(L"Foreground", theme.foreground) &&
           put(L"Accent", theme.accent) && put(L"Font", theme.font) && put(L"Opacity", theme.opacity) &&
           put(L"Language", int(language)) && put(L"Collapsed", collapsed) &&
           put(L"QuickKey", quickKey) && put(L"QuickEnabled", quickEnabled);
}

path startupShortcut() {
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Startup, KF_FLAG_DEFAULT, nullptr, &folder)))
        return {};
    path shortcut(folder);
    CoTaskMemFree(folder);
    return shortcut / L"DesktopTodoBoard.lnk";
}

bool setStartup(const path &shortcut, bool enabled, const path &customData) {
    if (shortcut.empty()) return false;
    if (!enabled)
        return DeleteFileW(shortcut.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;

    wchar_t exe[32768];
    DWORD size = GetModuleFileNameW(nullptr, exe, DWORD(std::size(exe)));
    if (!size || size >= std::size(exe)) return false;
    Microsoft::WRL::ComPtr<IShellLinkW> link;
    Microsoft::WRL::ComPtr<IPersistFile> file;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) ||
        FAILED(link->SetPath(exe)) || FAILED(link.As(&file)))
        return false;
    if (!customData.empty()) {
        auto args = L"--data \"" + customData.wstring() + L"\"";
        if (FAILED(link->SetArguments(args.c_str()))) return false;
    }
    return SUCCEEDED(file->Save(shortcut.c_str(), TRUE));
}
