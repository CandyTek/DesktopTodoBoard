#pragma once
#include "preferences.h"
struct Workspaces;

void showLicenses(HWND owner, const Preferences &prefs);
void showAbout(HWND owner, const Preferences &prefs);
void openWebsite(HWND owner, const Preferences &prefs);
bool editTheme(HWND owner, Preferences &prefs, void (*preview)());
bool editHotkey(HWND owner, Preferences &prefs, bool (*apply)(WORD));
bool editWorkspace(HWND owner, const Preferences &prefs, Workspaces &spaces, bool create);
