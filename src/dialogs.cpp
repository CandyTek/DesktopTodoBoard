#include "dialogs.h"
#include "dav.h"
#include "panel.h"
#include "resources.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <string>

namespace {
constexpr wchar_t website[] = L"https://github.com/CandyTek/DesktopTodoBoard";

std::wstring licenseText(int id, const Preferences &prefs) {
    auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    auto data = LockResource(LoadResource(nullptr, resource));
    int bytes = int(SizeofResource(nullptr, resource));
    if (!data || !bytes)
        return prefs.tr(label::licenseError);
    std::wstring text(bytes, 0);
    text.resize(MultiByteToWideChar(CP_UTF8, 0, static_cast<const char *>(data), bytes, text.data(), bytes));
    std::wstring result;
    for (auto ch : text) {
        if (ch == L'\n') result += L"\r\n";
        else if (ch != L'\r') result += ch;
    }
    return result;
}

INT_PTR CALLBACK LicenseProc(HWND dialog, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        const auto &prefs = *reinterpret_cast<const Preferences *>(lp);
        SetWindowTextW(dialog, prefs.tr(label::licenses));
        SetDlgItemTextW(dialog, IDOK, prefs.tr(label::close));
        auto notices = std::wstring(L"DesktopTodoBoard\r\n") + website + L"\r\n\r\n" +
                       prefs.tr(label::lightSticker) + L"\r\nhttps://github.com/JasperZhang320/LightSticker\r\n\r\n" +
                       licenseText(IDR_LICENSE, prefs) + L"\r\n\r\n" + prefs.tr(label::deskNote) +
                       L"\r\nhttps://github.com/yophon/desknote\r\n\r\n" + licenseText(IDR_DESKNOTE, prefs) +
                       L"\r\n\r\ngithub-releases-autoupdater\r\n"
                       L"https://github.com/CandyTek/github-releases-autoupdater\r\n\r\n" + licenseText(IDR_UPDATER, prefs) +
                       L"\r\n\r\nnlohmann/json\r\n" + licenseText(IDR_JSON, prefs);
        SetDlgItemTextW(dialog, IDC_NOTICES, notices.c_str());
        SetFocus(GetDlgItem(dialog, IDOK));
        return FALSE;
    }
    if (msg == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)) {
        EndDialog(dialog, LOWORD(wp));
        return TRUE;
    }
    return FALSE;
}

INT_PTR CALLBACK AboutProc(HWND dialog, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        const auto &prefs = *reinterpret_cast<const Preferences *>(lp);
        SetWindowTextW(dialog, prefs.tr(label::about));
        SetDlgItemTextW(dialog, IDC_DESCRIPTION, prefs.tr(label::description));
        SetDlgItemTextW(dialog, IDC_WEBSITE, prefs.tr(label::website));
        SetDlgItemTextW(dialog, IDC_LICENSES, prefs.tr(label::licenses));
        SetDlgItemTextW(dialog, IDOK, prefs.tr(label::close));
        SetFocus(GetDlgItem(dialog, IDOK));
        return FALSE;
    }
    if (msg != WM_COMMAND) return FALSE;
    const auto &prefs = *reinterpret_cast<const Preferences *>(GetWindowLongPtrW(dialog, DWLP_USER));
    switch (LOWORD(wp)) {
    case IDC_WEBSITE: openWebsite(dialog, prefs); break;
    case IDC_LICENSES: showLicenses(dialog, prefs); break;
    case IDOK:
    case IDCANCEL: EndDialog(dialog, LOWORD(wp)); break;
    default: return FALSE;
    }
    return TRUE;
}

struct HotkeyDialog {
    const Preferences &prefs;
    bool (*apply)(WORD);
    WORD &key;
    bool &enabled;
    const label::Text &title, &hint;
};

INT_PTR CALLBACK HotkeyProc(HWND dialog, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        auto &state = *reinterpret_cast<HotkeyDialog *>(lp);
        auto &prefs = state.prefs;
        SetWindowTextW(dialog, prefs.tr(state.title));
        SetDlgItemTextW(dialog, IDC_ENABLE_KEY, prefs.tr(label::enableKey));
        SetDlgItemTextW(dialog, IDC_CLEAR_KEY, prefs.tr(label::clear));
        SetDlgItemTextW(dialog, IDC_KEY_HINT, prefs.tr(state.hint));
        SetDlgItemTextW(dialog, IDOK, prefs.tr(label::ok));
        SetDlgItemTextW(dialog, IDCANCEL, prefs.tr(label::cancel));
        CheckDlgButton(dialog, IDC_ENABLE_KEY, state.enabled ? BST_CHECKED : BST_UNCHECKED);
        SendDlgItemMessageW(dialog, IDC_HOTKEY, HKM_SETHOTKEY, state.key, 0);
        return TRUE;
    }
    if (msg != WM_COMMAND) return FALSE;
    int id = LOWORD(wp);
    if (id == IDC_CLEAR_KEY) {
        SendDlgItemMessageW(dialog, IDC_HOTKEY, HKM_SETHOTKEY, 0, 0);
        CheckDlgButton(dialog, IDC_ENABLE_KEY, BST_UNCHECKED);
        SetFocus(GetDlgItem(dialog, IDC_HOTKEY));
        return TRUE;
    }
    if (id == IDOK) {
        auto &state = *reinterpret_cast<HotkeyDialog *>(GetWindowLongPtrW(dialog, DWLP_USER));
        WORD key = WORD(SendDlgItemMessageW(dialog, IDC_HOTKEY, HKM_GETHOTKEY, 0, 0));
        bool enabled = IsDlgButtonChecked(dialog, IDC_ENABLE_KEY) == BST_CHECKED;
        if ((enabled && !key) || !state.apply(enabled ? key : 0)) {
            MessageBoxW(dialog, state.prefs.tr(label::keyError), state.prefs.tr(state.title), MB_ICONWARNING);
            SetFocus(GetDlgItem(dialog, IDC_HOTKEY));
            return TRUE;
        }
        state.key = key;
        state.enabled = enabled;
    } else if (id != IDCANCEL) return FALSE;
    EndDialog(dialog, id);
    return TRUE;
}

struct WorkspaceDialog {
    const Preferences &prefs;
    Workspaces &spaces;
    bool create;
};

INT_PTR CALLBACK WorkspaceProc(HWND dialog, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        auto &state = *reinterpret_cast<WorkspaceDialog *>(lp);
        auto &prefs = state.prefs;
        SetWindowTextW(dialog, prefs.tr(state.create ? label::newWorkspace : label::renameWorkspace));
        SetDlgItemTextW(dialog, IDC_NAME_LABEL, prefs.tr(label::workspaceName));
        SetDlgItemTextW(dialog, IDOK, prefs.tr(label::ok));
        SetDlgItemTextW(dialog, IDCANCEL, prefs.tr(label::cancel));
        if (!state.create)
            SetDlgItemTextW(dialog, IDC_NAME, state.spaces.current().name.c_str());
        return TRUE;
    }
    if (msg != WM_COMMAND) return FALSE;
    int id = LOWORD(wp);
    if (id == IDOK) {
        auto &state = *reinterpret_cast<WorkspaceDialog *>(GetWindowLongPtrW(dialog, DWLP_USER));
        HWND input = GetDlgItem(dialog, IDC_NAME);
        int len = GetWindowTextLengthW(input);
        std::wstring name(size_t(len) + 1, 0);
        name.resize(GetWindowTextW(input, name.data(), len + 1));
        if (!state.spaces.setName(name, state.create)) {
            MessageBoxW(dialog, state.prefs.tr(label::invalidName), state.prefs.tr(label::workspaceName),
                        MB_ICONWARNING);
            SetFocus(input);
            return TRUE;
        }
    } else if (id != IDCANCEL) return FALSE;
    EndDialog(dialog, id);
    return TRUE;
}

struct DockRangeDialog {
    const Preferences &prefs;
    DockRange range;

    void refresh(HWND dialog) const {
        auto show = [&](int slider, int labelId, int value, LPCWSTR unit) {
            SendDlgItemMessageW(dialog, slider, TBM_SETPOS, TRUE, value);
            auto text = std::to_wstring(value) + unit;
            SetDlgItemTextW(dialog, labelId, text.c_str());
        };
        show(IDC_EDGE_DEPTH, IDC_EDGE_DEPTH_VALUE, range.depth, L" px");
        show(IDC_EDGE_LENGTH, IDC_EDGE_LENGTH_VALUE, range.lengthPercent, L"%");
        show(IDC_EDGE_STRIP, IDC_EDGE_STRIP_VALUE, range.strip, L" px");
        InvalidateRect(GetDlgItem(dialog, IDC_EDGE_PREVIEW), nullptr, FALSE);
    }
};

INT_PTR CALLBACK DockRangeProc(HWND dialog, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        auto &state = *reinterpret_cast<DockRangeDialog *>(lp);
        const auto &prefs = state.prefs;
        SetWindowTextW(dialog, prefs.tr(label::edgeRange));
        SetDlgItemTextW(dialog, IDC_EDGE_DEPTH_LABEL, prefs.tr(label::edgeDepth));
        SetDlgItemTextW(dialog, IDC_EDGE_LENGTH_LABEL, prefs.tr(label::edgeLength));
        SetDlgItemTextW(dialog, IDC_EDGE_STRIP_LABEL, prefs.tr(label::edgeStrip));
        SetDlgItemTextW(dialog, IDC_EDGE_HINT, prefs.tr(label::edgeHint));
        SetDlgItemTextW(dialog, IDC_DEFAULTS, prefs.tr(label::edgeDefaults));
        SetDlgItemTextW(dialog, IDOK, prefs.tr(label::ok));
        SetDlgItemTextW(dialog, IDCANCEL, prefs.tr(label::cancel));
        auto bounds = [&](int slider, int low, int high) {
            SendDlgItemMessageW(dialog, slider, TBM_SETRANGE, FALSE, MAKELONG(low, high));
        };
        bounds(IDC_EDGE_DEPTH, DockRange::minDepth, DockRange::maxDepth);
        bounds(IDC_EDGE_LENGTH, DockRange::minLength, DockRange::maxLength);
        bounds(IDC_EDGE_STRIP, DockRange::minStrip, DockRange::maxStrip);
        state.refresh(dialog);
        return TRUE;
    }
    auto state = reinterpret_cast<DockRangeDialog *>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (!state) return FALSE;
    if (msg == WM_DRAWITEM && wp == IDC_EDGE_PREVIEW) {
        drawDockSample(*reinterpret_cast<DRAWITEMSTRUCT *>(lp), state->prefs, state->range);
        return TRUE;
    }
    if (msg == WM_HSCROLL) {
        auto value = [&](int id) { return int(SendDlgItemMessageW(dialog, id, TBM_GETPOS, 0, 0)); };
        state->range = {value(IDC_EDGE_DEPTH), value(IDC_EDGE_LENGTH), value(IDC_EDGE_STRIP)};
        state->refresh(dialog);
        return TRUE;
    }
    if (msg != WM_COMMAND) return FALSE;
    int id = LOWORD(wp);
    if (id == IDC_DEFAULTS) {
        state->range = {};
        state->refresh(dialog);
    } else if (id == IDOK || id == IDCANCEL) EndDialog(dialog, id);
    else return FALSE;
    return TRUE;
}

struct ThemeDialog {
    Preferences &prefs;
    void (*preview)();
    COLORREF custom[16]{};

    DWORD &color(int id) {
        if (id == IDC_BACKGROUND) return prefs.theme.background;
        if (id == IDC_FOREGROUND) return prefs.theme.foreground;
        return prefs.theme.accent;
    }

    void refresh(HWND dialog, bool slidersOnly = false) {
        InvalidateRect(GetDlgItem(dialog, IDC_SAMPLE), nullptr, FALSE);
        const Theme &t = prefs.theme;
        int transparency = MulDiv(255 - t.opacity, 100, 255);
        auto percent = std::to_wstring(transparency) + L"%";
        SetDlgItemTextW(dialog, IDC_OPACITY_VALUE, percent.c_str());
        SetDlgItemInt(dialog, IDC_FONT_VALUE, t.font, FALSE);
        if (slidersOnly) return;
        SendDlgItemMessageW(dialog, IDC_OPACITY, TBM_SETPOS, TRUE, transparency);
        SendDlgItemMessageW(dialog, IDC_FONT_SIZE, TBM_SETPOS, TRUE, t.font);
        for (int id : {IDC_BACKGROUND, IDC_FOREGROUND, IDC_ACCENT}) {
            wchar_t hex[8];
            swprintf_s(hex, L"#%06lX", color(id));
            SetDlgItemTextW(dialog, id, hex);
            InvalidateRect(GetDlgItem(dialog, id), nullptr, TRUE);
        }
    }
};

void drawSwatch(const DRAWITEMSTRUCT &item, DWORD color) {
    HDC dc = item.hDC;
    RECT r = item.rcItem;
    int saved = SaveDC(dc);
    FillRect(dc, &r, GetSysColorBrush((item.itemState & ODS_SELECTED) ? COLOR_3DLIGHT : COLOR_WINDOW));
    FrameRect(dc, &r, GetSysColorBrush((item.itemState & ODS_FOCUS) ? COLOR_HIGHLIGHT : COLOR_3DSHADOW));
    int inset = (r.bottom - r.top) / 5;
    InflateRect(&r, -inset, -inset);
    RECT swatch = r;
    swatch.right = r.left + (r.right - r.left) / 3;
    SetDCBrushColor(dc, Theme::colorRef(color));
    FillRect(dc, &swatch, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    FrameRect(dc, &swatch, GetSysColorBrush(COLOR_3DSHADOW));
    r.left = swatch.right;
    wchar_t hex[8]{};
    GetWindowTextW(item.hwndItem, hex, int(std::size(hex)));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    DrawTextW(dc, hex, -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    if ((item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT)) DrawFocusRect(dc, &r);
    RestoreDC(dc, saved);
}

INT_PTR CALLBACK ThemeProc(HWND dialog, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        auto &state = *reinterpret_cast<ThemeDialog *>(lp);
        const auto &prefs = state.prefs;
        SetWindowTextW(dialog, prefs.tr(label::theme));
        SetDlgItemTextW(dialog, IDC_BACKGROUND_LABEL, prefs.tr(label::background));
        SetDlgItemTextW(dialog, IDC_FOREGROUND_LABEL, prefs.tr(label::foreground));
        SetDlgItemTextW(dialog, IDC_ACCENT_LABEL, prefs.tr(label::accent));
        SetDlgItemTextW(dialog, IDC_OPACITY_LABEL, prefs.tr(label::transparency));
        SetDlgItemTextW(dialog, IDC_FONT_LABEL, prefs.tr(label::font));
        SetDlgItemTextW(dialog, IDC_DEFAULTS, prefs.tr(label::defaults));
        SetDlgItemTextW(dialog, IDOK, prefs.tr(label::ok));
        SetDlgItemTextW(dialog, IDCANCEL, prefs.tr(label::cancel));
        SendDlgItemMessageW(dialog, IDC_OPACITY, TBM_SETRANGE, FALSE, MAKELONG(0, 100));
        SendDlgItemMessageW(dialog, IDC_FONT_SIZE, TBM_SETRANGE, FALSE, MAKELONG(Theme::minFont, Theme::maxFont));
        state.refresh(dialog);
        return TRUE;
    }
    auto state = reinterpret_cast<ThemeDialog *>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (!state) return FALSE;
    auto &theme = state->prefs.theme;
    if (msg == WM_DRAWITEM && wp == IDC_SAMPLE) {
        drawThemeSample(*reinterpret_cast<DRAWITEMSTRUCT *>(lp), state->prefs);
        return TRUE;
    }
    if (msg == WM_DRAWITEM && wp >= IDC_BACKGROUND && wp <= IDC_ACCENT) {
        drawSwatch(*reinterpret_cast<DRAWITEMSTRUCT *>(lp), state->color(int(wp)));
        return TRUE;
    }
    if (msg == WM_HSCROLL) {
        HWND slider = reinterpret_cast<HWND>(lp);
        int pos = int(SendMessageW(slider, TBM_GETPOS, 0, 0));
        if (slider == GetDlgItem(dialog, IDC_OPACITY))
            theme.opacity = pos == 100 ? 1 : MulDiv(100 - pos, 255, 100);
        else if (slider == GetDlgItem(dialog, IDC_FONT_SIZE))
            theme.font = pos;
        else return FALSE;
    } else if (msg == WM_COMMAND) {
        int id = LOWORD(wp);
        if (id == IDOK || id == IDCANCEL) {
            EndDialog(dialog, id);
            return TRUE;
        }
        if (id == IDC_DEFAULTS) {
            theme = Theme{};
        } else if (id >= IDC_BACKGROUND && id <= IDC_ACCENT) {
            DWORD &color = state->color(id);
            CHOOSECOLORW picker{};
            picker.lStructSize = sizeof(picker);
            picker.hwndOwner = dialog;
            picker.rgbResult = Theme::colorRef(color);
            picker.lpCustColors = state->custom;
            picker.Flags = CC_FULLOPEN | CC_RGBINIT;
            if (!ChooseColorW(&picker)) return TRUE;
            color = Theme::colorRef(picker.rgbResult);
        } else return FALSE;
    } else return FALSE;
    state->refresh(dialog, msg == WM_HSCROLL);
    state->preview();
    return TRUE;
}
struct DavDialog {
    const Preferences &prefs;
    syncboard::Service &service;
};

INT_PTR CALLBACK DavProc(HWND dialog, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) SetWindowLongPtrW(dialog, DWLP_USER, lp);
    auto state = reinterpret_cast<DavDialog *>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (!state) return FALSE;
    auto &prefs = state->prefs;
    auto &service = state->service;
    auto &old = service.account;
    if (msg == WM_INITDIALOG) {
        auto labelFor = [&](int id, const label::Text &t) { SetDlgItemTextW(dialog, id, prefs.tr(t)); };
        SetWindowTextW(dialog, prefs.tr(label::dav));
        labelFor(IDC_DAV_URL_LABEL, label::davUrl);
        labelFor(IDC_DAV_USER_LABEL, label::davUser);
        labelFor(IDC_DAV_PASS_LABEL, label::davPass);
        labelFor(IDC_DAV_AUTO, label::davAuto);
        labelFor(IDC_DAV_HINT, label::davHint);
        labelFor(IDC_DAV_FORGET, label::davForget);
        labelFor(IDOK, label::davSave);
        labelFor(IDCANCEL, label::cancel);
        SetDlgItemTextW(dialog, IDC_DAV_URL, old.url.c_str());
        SetDlgItemTextW(dialog, IDC_DAV_USER, old.user.c_str());
        SetDlgItemTextW(dialog, IDC_DAV_STATUS, service.status.c_str());
        CheckDlgButton(dialog, IDC_DAV_AUTO, old.automatic ? BST_CHECKED : BST_UNCHECKED);
        EnableWindow(GetDlgItem(dialog, IDC_DAV_FORGET), old.configured());
        if (old.configured()) SendDlgItemMessageW(dialog, IDC_DAV_PASS, EM_SETCUEBANNER, TRUE,
                                                  reinterpret_cast<LPARAM>(prefs.tr(label::davSaved)));
        return TRUE;
    }
    if (msg != WM_COMMAND) return FALSE;
    auto get = [&](int id) {
        std::wstring s(size_t(GetWindowTextLengthW(GetDlgItem(dialog, id))) + 1, 0);
        s.resize(GetDlgItemTextW(dialog, id, s.data(), int(s.size())));
        return s;
    };
    try {
        switch (LOWORD(wp)) {
        case IDCANCEL:
            EndDialog(dialog, IDCANCEL);
            return TRUE;
        case IDC_DAV_FORGET:
            if (MessageBoxW(dialog, prefs.tr(label::davForgetAsk), prefs.tr(label::dav),
                            MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES) {
                service.configure({});
                EndDialog(dialog, IDOK);
            }
            return TRUE;
        case IDOK: {
            syncboard::Account next;
            next.url = trim(get(IDC_DAV_URL));
            if (!next.url.empty() && next.url.back() != L'/') next.url += L'/';
            if (next.url == L"https://dav.jianguoyun.com/dav/") next.url += L"DesktopTodoBoard/";
            next.user = trim(get(IDC_DAV_USER));
            next.password = get(IDC_DAV_PASS);
            next.automatic = IsDlgButtonChecked(dialog, IDC_DAV_AUTO) == BST_CHECKED;
            bool same = old.configured() && old.url == next.url && old.user == next.user;
            next.key = same ? old.key : newId();
            if (same && next.password.empty()) next.password = old.password;
            if (!syncboard::validAccount(next)) {
                MessageBoxW(dialog, prefs.tr(label::davInvalid), prefs.tr(label::dav), MB_ICONWARNING);
                return TRUE;
            }
            service.configure(next);
            EndDialog(dialog, IDOK);
            return TRUE;
        }
        }
    } catch (const std::exception &) {
        MessageBoxW(dialog, prefs.tr(label::davDataError), prefs.tr(label::dav), MB_ICONWARNING);
    }
    return FALSE;
}
} // namespace

bool editDav(HWND owner, const Preferences &prefs, syncboard::Service &service) {
    DavDialog state{prefs, service};
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_DAV), owner, DavProc,
                           reinterpret_cast<LPARAM>(&state)) == IDOK;
}

bool editHotkey(HWND owner, Preferences &prefs, bool (*apply)(WORD), bool raise) {
    HotkeyDialog state{prefs, apply, raise ? prefs.raiseKey : prefs.quickKey,
                       raise ? prefs.raiseEnabled : prefs.quickEnabled,
                       raise ? label::raiseHotkey : label::hotkey, raise ? label::raiseHint : label::keyHint};
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_HOTKEY), owner, HotkeyProc,
                           reinterpret_cast<LPARAM>(&state)) == IDOK;
}

bool editWorkspace(HWND owner, const Preferences &prefs, Workspaces &spaces, bool create) {
    WorkspaceDialog state{prefs, spaces, create};
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_WORKSPACE), owner, WorkspaceProc,
                           reinterpret_cast<LPARAM>(&state)) == IDOK;
}

void showLicenses(HWND owner, const Preferences &prefs) {
    DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_LICENSE), owner, LicenseProc,
                    reinterpret_cast<LPARAM>(&prefs));
}

void showAbout(HWND owner, const Preferences &prefs) {
    DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_ABOUT), owner, AboutProc,
                    reinterpret_cast<LPARAM>(&prefs));
}

void openWebsite(HWND owner, const Preferences &prefs) {
    if (reinterpret_cast<INT_PTR>(ShellExecuteW(owner, L"open", website, nullptr, nullptr, SW_SHOWNORMAL)) <= 32) {
        auto message = std::wstring(prefs.tr(label::webError)) + L"\n" + website;
        MessageBoxW(owner, message.c_str(), prefs.tr(label::title), MB_ICONWARNING);
    }
}

bool editTheme(HWND owner, Preferences &prefs, void (*preview)()) {
    ThemeDialog state{prefs, preview};
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_THEME), owner, ThemeProc,
                           reinterpret_cast<LPARAM>(&state)) == IDOK;
}

bool editDockRange(HWND owner, Preferences &prefs) {
    DockRangeDialog state{prefs, prefs.modes.range};
    if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_EDGE_RANGE), owner, DockRangeProc,
                        reinterpret_cast<LPARAM>(&state)) != IDOK)
        return false;
    prefs.modes.range = state.range;
    return true;
}
