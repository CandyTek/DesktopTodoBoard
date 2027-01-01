#pragma once
#include "preferences.h"
struct Workspaces;
namespace syncboard { struct Service; }
bool editDav(HWND owner, const Preferences &prefs, syncboard::Service &service);

void showLicenses(HWND owner, const Preferences &prefs);
void showAbout(HWND owner, const Preferences &prefs);
void openWebsite(HWND owner, const Preferences &prefs);
bool editTheme(HWND owner, Preferences &prefs, void (*preview)());
bool editDockRange(HWND owner, Preferences &prefs);
bool editHotkey(HWND owner, Preferences &prefs, bool (*apply)(WORD), bool raise = false);
bool editWorkspace(HWND owner, const Preferences &prefs, Workspaces &spaces, bool create);
