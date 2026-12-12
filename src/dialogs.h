#pragma once
#include "preferences.h"

void showLicenses(HWND owner, const Preferences &prefs);
void showAbout(HWND owner, const Preferences &prefs);
void openWebsite(HWND owner, const Preferences &prefs);
bool editTheme(HWND owner, Preferences &prefs, void (*preview)());
