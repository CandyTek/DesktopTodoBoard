// Adapted from LightSticker (LICENSE). Desktop ownership follows DeskNote
// (LICENSE-DeskNote). Keep the panel above the wallpaper and below apps.
#include "panel.h"
#include "dialogs.h"
#include <windowsx.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <utility>

#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' " \
                        "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {
constexpr wchar_t kClass[] = L"DesktopTodoBoard.Main";
constexpr UINT kTray = WM_APP + 1, kFinish = WM_APP + 2, kReload = WM_APP + 3;
const UINT shellReady = RegisterWindowMessageW(L"TaskbarCreated");

struct Application {
    Panel panel;
    Store store;
    fs::path ini, customData;
    HWND window{}, editor{}, edit{};
    HFONT font{};
    HINSTANCE instance{};
    int editing = -1, maxRows = 24, dpi = 96, wheel = 0;
    POINT pos{}, anchor{}, start{};
    Hit pressed;
    int anchorWidth{}, anchorHeight{};
    bool composing = false, finishing = false, moving = false;
    int px(int value) const { return MulDiv(value, dpi, 96); }
    int dip(int value) const { return MulDiv(value, 96, dpi); }
} app;
Panel &p = app.panel;

void tray(DWORD op) {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.uID = 1;
    n.hWnd = app.window;
    n.uFlags = NIF_MESSAGE | NIF_TIP | NIF_ICON;
    n.uCallbackMessage = kTray;
    n.hIcon = LoadIconW(app.instance, MAKEINTRESOURCEW(1));
    wcscpy_s(n.szTip, p.tr(label::tip));
    Shell_NotifyIconW(op, &n);
}

void attach() {
    HWND shell = FindWindowW(L"Progman", nullptr);
    if (!shell) {
        SetTimer(app.window, 1, 2000, nullptr);
        return;
    }
    KillTimer(app.window, 1);
    SetWindowLongPtrW(app.window, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(shell));
    SetWindowPos(app.window, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void saveSettings() {
    auto put = [](LPCWSTR key, int n) {
        WritePrivateProfileStringW(L"Panel", key, std::to_wstring(n).c_str(), app.ini.c_str());
    };
    put(L"X", app.pos.x);
    put(L"Y", app.pos.y);
    put(L"Width", p.width);
    put(L"Rows", app.maxRows);
    if (!p.savePreferences(app.ini))
        MessageBoxW(app.window, p.tr(label::settingsError), p.tr(label::title), MB_ICONWARNING);
    put(L"Locked", p.locked);
    put(L"Compact", p.compact);
    put(L"HideDone", p.hideDone);
    put(L"Raise", p.raise);
    put(L"ShowArrows", p.showArrows);
    put(L"ShowEdit", p.showEdit);
    put(L"ConfirmDelete", p.confirmDelete);
}

RECT workArea(POINT pos) {
    HMONITOR monitor = MonitorFromPoint(pos, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(monitor, &info);
    UINT x = 96, y = 96;
    if (SUCCEEDED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &x, &y)))
        app.dpi = int(x);
    return info.rcWork;
}

void loadSettings(bool reset = false) {
    auto get = [reset](LPCWSTR key, int fallback) {
        return reset ? fallback : int(GetPrivateProfileIntW(L"Panel", key, fallback, app.ini.c_str()));
    };
    const RECT area = workArea({0, 0});
    p.width = std::clamp(get(L"Width", 1000), 360, 3000);
    p.locked = get(L"Locked", 0) != 0;
    p.compact = get(L"Compact", 0) != 0;
    p.hideDone = get(L"HideDone", 0) != 0;
    p.raise = get(L"Raise", 1) != 0;
    p.showArrows = get(L"ShowArrows", 0) != 0;
    p.showEdit = get(L"ShowEdit", 0) != 0;
    p.confirmDelete = get(L"ConfirmDelete", 1) != 0;
    app.maxRows = std::clamp(get(L"Rows", 24), 2, 120);
    app.pos = {get(L"X", std::max<int>(area.left, area.right - app.px(p.width + 25))),
               get(L"Y", area.top + app.px(27))};
    p.sync();
}

// Repaint only on changes. The compositor retains the finished pixels.
void redraw() {
    InvalidateRect(app.window, nullptr, FALSE);
}

void layout() {
    auto area = workArea(app.pos);
    p.width = std::min(p.width, std::max(360, app.dip(area.right - area.left)));
    p.capacity = std::clamp((app.dip(area.bottom - area.top) - p.top() - 72) / p.line(), 1, app.maxRows);
    p.first = std::clamp(p.first, 0, p.lines() - p.shown());
    auto &pos = app.pos;
    pos.x = std::clamp(pos.x, area.left, std::max(area.left, area.right - app.px(p.width)));
    pos.y = std::clamp(pos.y, area.top, std::max(area.top, area.bottom - app.px(p.height())));
    redraw();
}

bool draw() {
    SIZE size{app.px(p.width), app.px(p.height())};
    BITMAPINFO info{};
    auto &h = info.bmiHeader;
    h.biSize = sizeof(h);
    h.biWidth = size.cx;
    h.biHeight = -size.cy;
    h.biPlanes = 1;
    h.biBitCount = 32;
    HDC dc = CreateCompatibleDC(nullptr);
    void *pixels = nullptr;
    HBITMAP surface = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    bool ok = false;
    if (surface && dc) {
        p.paint(pixels, size.cx, size.cy, app.dpi / 96.f);
        HGDIOBJ previous = SelectObject(dc, surface);
        BLENDFUNCTION alpha{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        POINT origin{};
        ok =
            UpdateLayeredWindow(app.window, nullptr, &app.pos, &size, dc, &origin, 0, &alpha, ULW_ALPHA) != 0;
        SelectObject(dc, previous);
    }
    DeleteObject(surface);
    DeleteDC(dc);
    return ok;
}

bool commit(Board next, int select) {
    try {
        app.store.save(next);
    } catch (const std::exception &) {
        MessageBoxW(app.editor ? app.editor : app.window,
                    p.tr(label::saveError),
                    p.tr(label::title), MB_OK | MB_ICONWARNING);
        return false;
    }
    p.board = std::move(next);
    p.sync();
    layout();
    if (select >= 0)
        p.reveal(select);
    else
        p.selected = -1;
    return true;
}

void reload() {
    if (app.edit || GetCapture() == app.window)
        return;
    try {
        p.board = app.store.reload();
        p.selected = -1;
        p.sync();
        layout();
    } catch (const std::exception &) {
        MessageBoxW(app.window, p.tr(label::reloadError), p.tr(label::title),
                    MB_ICONWARNING);
    }
}

bool finishEdit(bool save) {
    if (!app.edit)
        return true;
    if (app.finishing)
        return false;
    app.finishing = true;
    if (save) {
        int len = GetWindowTextLengthW(app.edit);
        std::wstring s(size_t(len) + 1, 0);
        s.resize(GetWindowTextW(app.edit, s.data(), len + 1));
        s = trim(s);
        if (!s.empty()) {
            Board next = p.board;
            int index = app.editing;
            if (index < 0) {
                next.tasks.push_back({s});
                index = p.count();
            } else
                next.tasks[p.rows[index]].text = s;
            if (!commit(std::move(next), index)) {
                app.finishing = false;
                SetFocus(app.edit);
                return false;
            }
        }
    }
    app.edit = nullptr;
    DestroyWindow(std::exchange(app.editor, nullptr));
    DeleteObject(std::exchange(app.font, nullptr));
    app.composing = app.finishing = false;
    return true;
}

LRESULT CALLBACK EditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_IME_STARTCOMPOSITION)
        app.composing = true;
    if (msg == WM_IME_ENDCOMPOSITION)
        app.composing = false;
    if (!app.composing && (wp == VK_RETURN || wp == VK_ESCAPE) && (msg == WM_KEYDOWN || msg == WM_CHAR)) {
        if (msg == WM_KEYDOWN && wp == VK_RETURN && GetKeyState(VK_SHIFT) < 0) {
            SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"\r\n"));
            return 0;
        }
        if (msg == WM_KEYDOWN)
            PostMessageW(app.window, kFinish, wp == VK_RETURN, reinterpret_cast<LPARAM>(hwnd));
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == 'A' && GetKeyState(VK_CONTROL) < 0) {
        SendMessageW(hwnd, EM_SETSEL, 0, -1);
        return 0;
    }
    if (msg == WM_KILLFOCUS && app.edit == hwnd && !app.finishing)
        PostMessageW(app.window, kFinish, TRUE, reinterpret_cast<LPARAM>(hwnd));
    return DefSubclassProc(hwnd, msg, wp, lp);
}

void fitEditor() {
    int lines = int(SendMessageW(app.edit, EM_GETLINECOUNT, 0, 0));
    int h = app.px((app.editing < 0 ? 49 : p.line()) + (std::clamp(lines, 1, 8) - 1) * p.line());
    int w = app.px(p.width - 78);
    int inset = std::max(0, (app.px(app.editing < 0 ? 49 : p.line()) -
                             app.px(p.theme.font) * 4 / 3) / 2);
    int y = app.pos.y + app.px(app.editing < 0 ? p.bottom()+6 : p.rowY(app.editing));
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(MonitorFromWindow(app.window, MONITOR_DEFAULTTONEAREST), &info);
    y = std::max<int>(info.rcWork.top, std::min<int>(y, info.rcWork.bottom-h));
    MoveWindow(app.editor, app.pos.x + app.px(55), y, w, h, TRUE);
    MoveWindow(app.edit, app.px(6), inset, w-app.px(12), h-app.px(2)-inset, TRUE);
    SendMessageW(app.edit, EM_SCROLLCARET, 0, 0);
}

LRESULT CALLBACK EditorProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_COMMAND && HIWORD(wp) == EN_CHANGE && app.edit) {
        fitEditor();
        return 0;
    }
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rect{};
        GetClientRect(hwnd, &rect);
        SetDCBrushColor(dc, Theme::colorRef(p.theme.background));
        FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        rect.top = rect.bottom - app.px(2);
        SetDCBrushColor(dc, Theme::colorRef(p.theme.accent));
        FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_CTLCOLOREDIT) {
        auto dc = reinterpret_cast<HDC>(wp);
        SetBkColor(dc, Theme::colorRef(p.theme.background));
        SetDCBrushColor(dc, Theme::colorRef(p.theme.background));
        SetTextColor(dc, Theme::colorRef(p.theme.foreground));
        return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
    }
    if (msg == WM_CLOSE) {
        finishEdit(true);
        return 0;
    }
    if (msg == WM_SETFOCUS && app.edit) {
        SetFocus(app.edit);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// A temporary owned popup keeps Windows' native caret, selection and IME
// outside the per-pixel layered surface. It is closed on focus loss.
void beginEdit(int index) {
    if (app.edit || index >= p.count())
        return;
    if (index >= 0)
        p.reveal(index);
    app.editing = index;
    int y = index < 0 ? p.bottom() + 6 : p.rowY(index);
    int h = app.px(index < 0 ? 49 : p.line()), w = app.px(p.width - 78);
    int size = app.px(p.theme.font);
    app.editor = CreateWindowExW(WS_EX_TOOLWINDOW, L"DesktopTodoBoard.Input", p.tr(label::editTitle),
                                 WS_POPUP | WS_CLIPCHILDREN, app.pos.x + app.px(55), app.pos.y + app.px(y), w,
                                 h, app.window, nullptr, app.instance, nullptr);
    if (!app.editor)
        return;
    auto text = index < 0 ? L"" : p.board.tasks[p.rows[index]].text.c_str();
    app.edit = CreateWindowExW(0, L"EDIT", text, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL |
                               ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, 0, 0, w, h, app.editor, nullptr,
                               app.instance, nullptr);
    if (!app.edit) {
        DestroyWindow(std::exchange(app.editor, nullptr));
        return;
    }
    LOGFONTW lf{};
    lf.lfHeight = -size;
    lf.lfWeight = FW_BOLD;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcscpy_s(lf.lfFaceName, L"Microsoft YaHei UI");
    app.font = CreateFontIndirectW(&lf);
    SendMessageW(app.edit, WM_SETFONT, reinterpret_cast<WPARAM>(app.font), TRUE);
    SendMessageW(app.edit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(p.tr(label::editHint)));
    SendMessageW(app.edit, EM_SETLIMITTEXT, 8192, 0);
    SendMessageW(app.edit, EM_SETSEL, 0, -1);
    SetWindowSubclass(app.edit, EditProc, 1, 0);
    fitEditor();
    ShowWindow(app.editor, SW_SHOW);
    SetFocus(app.edit);
    redraw();
}

void reorder(int from, int to) {
    if (!p.sameGroup(from, to) || from == to)
        return;
    Board b = p.board;
    b.move(p.rows[from], p.rows[to]);
    commit(std::move(b), to);
}

void act(Hit hit) {
    int i = hit.index;
    if (i >= p.count())
        return;
    switch (hit.action) {
    case Action::row:
        p.selected = i;
        redraw();
        break;
    case Action::add:
        beginEdit(-1);
        break;
    case Action::edit:
        beginEdit(i);
        break;
    case Action::up:
        reorder(i, i - 1);
        break;
    case Action::down:
        reorder(i, i + 1);
        break;
    case Action::check:
    case Action::remove: {
        if (i < 0)
            break;
        Board b = p.board;
        bool remove = hit.action == Action::remove;
        int task = p.rows[i];
        if (remove) {
            if (p.confirmDelete) {
                auto name = b.tasks[task].text;
                if (name.size() > 120) name = name.substr(0, 120) + L"…";
                auto prompt = std::wstring(p.tr(label::prompt)) + L"\n\n" + name;
                if (MessageBoxW(app.window, prompt.c_str(), p.tr(label::confirm),
                                MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
                    break;
            }
            b.erase(task);
            commit(std::move(b), i);
        } else {
            b.toggle(task);
            if (commit(std::move(b), i) && !p.hideDone)
                p.reveal(p.rowOf(task));
        }
        break;
    }
    case Action::filter:
        p.hideDone = !p.hideDone;
        p.first = 0;
        p.selected = -1;
        p.sync();
        layout();
        saveSettings();
        break;
    case Action::restore:
        if (!p.board.trash.empty()) {
            Board b = p.board;
            b.restore();
            bool revealDone = b.tasks.back().done && p.hideDone;
            if (commit(std::move(b), -1)) {
                if (revealDone) act({Action::filter});
                p.reveal(p.rowOf(int(p.board.tasks.size()) - 1));
            }
        }
        break;
    default:
        break;
    }
}

void applyLanguage() {
    SetWindowTextW(app.window, p.tr(label::title));
    tray(NIM_MODIFY);
    redraw();
}

void menu(int i) {
    if (app.edit && !finishEdit(true))
        return;
    enum Command {
        Add = 1, Edit, Remove, Restore, Filter, Raise, Arrows, EditButton, ConfirmDelete,
        Lock, Compact, Reset, Folder, Licenses, Reload, Exit, Toggle, Startup, Appearance,
        About, Website, System, Simplified, Traditional, English
    };
    HMENU m = CreatePopupMenu();
    auto item = [&](Command cmd, const label::Text &text, bool checked = false, bool enabled = true) {
        AppendMenuW(m, MF_STRING | (checked ? MF_CHECKED : 0) | (enabled ? 0 : MF_GRAYED), cmd, p.tr(text));
    };
    auto divider = [&] { AppendMenuW(m, MF_SEPARATOR, 0, nullptr); };
    if (i >= 0 && i < p.count()) {
        item(Edit, label::edit);
        item(Remove, label::remove);
        divider();
    }
    auto add = std::wstring(p.tr(label::add)) + L"\tCtrl+N";
    AppendMenuW(m, MF_STRING, Add, add.c_str());
    item(Restore, label::restore, false, !p.board.trash.empty());
    item(Filter, label::hide, p.hideDone);
    HMENU options = CreatePopupMenu();
    AppendMenuW(options, p.showArrows ? MF_CHECKED : 0, Arrows, p.tr(label::arrows));
    AppendMenuW(options, p.showEdit ? MF_CHECKED : 0, EditButton, p.tr(label::editButton));
    AppendMenuW(options, p.raise ? MF_CHECKED : 0, Raise, p.tr(label::raise));
    AppendMenuW(options, p.confirmDelete ? MF_CHECKED : 0, ConfirmDelete, p.tr(label::confirmDelete));
    AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(options), p.tr(label::options));
    divider();
    item(Compact, label::compact, p.compact);
    item(Lock, label::lock, p.locked);
    item(Reset, label::reset);
    divider();
    auto shortcut = startupShortcut();
    bool enabled = !shortcut.empty() && GetFileAttributesW(shortcut.c_str()) != INVALID_FILE_ATTRIBUTES;
    item(Startup, label::startup, enabled);
    item(Appearance, label::theme);
    HMENU languages = CreatePopupMenu();
    AppendMenuW(languages, MF_STRING, System, p.tr(label::system));
    AppendMenuW(languages, MF_STRING, Simplified, L"简体中文");
    AppendMenuW(languages, MF_STRING, Traditional, L"繁體中文");
    AppendMenuW(languages, MF_STRING, English, L"English");
    CheckMenuRadioItem(languages, System, English, System + UINT(p.language), MF_BYCOMMAND);
    AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(languages), p.tr(label::language));
    divider();
    item(Reload, label::reload);
    item(Folder, label::folder);
    item(Website, label::website);
    item(About, label::about);
    auto licenses = std::wstring(p.tr(label::licenses)) + L"…\tF1";
    AppendMenuW(m, MF_STRING, Licenses, licenses.c_str());
    divider();
    item(Toggle, IsWindowVisible(app.window) ? label::hidePanel : label::showPanel);
    item(Exit, label::exitApp);
    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(app.window);
    int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, app.window, nullptr);
    DestroyMenu(m);
    PostMessageW(app.window, WM_NULL, 0, 0);
    switch (id) {
    case Startup:
        if (!setStartup(shortcut, !enabled, app.customData))
            MessageBoxW(app.window, p.tr(label::startupError), p.tr(label::title), MB_ICONWARNING);
        return;
    case Appearance: {
        Theme original = p.theme;
        POINT position = app.pos;
        int first = p.first;
        if (!editTheme(app.window, p, layout)) {
            p.theme = original;
            app.pos = position;
            p.first = first;
            layout();
            return;
        }
        break;
    }
    case System:
    case Simplified:
    case Traditional:
    case English:
        p.language = Language(id - System);
        applyLanguage();
        break;
    case About:
        showAbout(app.window, p);
        return;
    case Website:
        openWebsite(app.window, p);
        return;
    case Add:
        ShowWindow(app.window, SW_SHOWNOACTIVATE);
        beginEdit(-1);
        return;
    case Edit:
        beginEdit(i);
        return;
    case Remove:
        act({Action::remove, i});
        return;
    case Restore:
        act({Action::restore});
        return;
    case Filter:
        act({Action::filter});
        return;
    case Raise:
        p.raise = !p.raise;
        p.selected = -1;
        p.first = 0;
        p.sync();
        break;
    case Arrows:
        p.showArrows = !p.showArrows;
        p.hot = {};
        break;
    case EditButton:
        p.showEdit = !p.showEdit;
        p.hot = {};
        break;
    case ConfirmDelete:
        p.confirmDelete = !p.confirmDelete;
        break;
    case Compact:
        p.compact = !p.compact;
        break;
    case Lock:
        p.locked = !p.locked;
        break;
    case Reset:
        loadSettings(true);
        ShowWindow(app.window, SW_SHOWNOACTIVATE);
        break;
    case Licenses:
        showLicenses(app.window, p);
        return;
    case Folder:
        ShellExecuteW(nullptr, L"open", app.ini.parent_path().c_str(), nullptr, nullptr, SW_SHOW);
        return;
    case Reload:
        reload();
        return;
    case Exit:
        PostMessageW(app.window, WM_CLOSE, 0, 0);
        return;
    case Toggle:
        ShowWindow(app.window, IsWindowVisible(app.window) ? SW_HIDE : SW_SHOWNOACTIVATE);
        return;
    default:
        return;
    }
    layout();
    saveSettings();
}

void keyDown(WPARAM key) {
    if (app.edit || GetCapture() == app.window)
        return;
    bool ctrl = GetKeyState(VK_CONTROL) < 0;
    int i = p.selected;
    if (ctrl && key == 'N')
        beginEdit(-1);
    else if (ctrl && key == 'Z')
        act({Action::restore});
    else if (key == VK_F1)
        showLicenses(app.window, p);
    else if (key == VK_F5)
        reload();
    else if (key == VK_ESCAPE) {
        p.selected = -1;
        redraw();
    } else if (key == VK_UP || key == VK_DOWN) {
        int to = i + (key == VK_UP ? -1 : 1);
        if (ctrl && i >= 0)
            reorder(i, to);
        else {
            p.reveal(to);
            redraw();
        }
    } else if (key == VK_RETURN && i < 0)
        beginEdit(-1);
    else if (i >= 0) {
        if (key == VK_F2 || key == VK_RETURN)
            beginEdit(i);
        if (key == VK_SPACE)
            act({Action::check, i});
        if (key == VK_DELETE)
            act({Action::remove, i});
    }
}

Hit hitAt(LPARAM lp) {
    return p.hit(app.dip(GET_X_LPARAM(lp)), app.dip(GET_Y_LPARAM(lp)));
}

// Run only while a task is being dragged through a list longer than the viewport.
void dragScroll() {
    POINT pt{};
    GetCursorPos(&pt);
    ScreenToClient(app.window, &pt);
    Hit hit = p.hit(app.dip(pt.x), app.dip(pt.y));
    if (hit.index < 0 || p.dragging < 0)
        return;
    int edge = app.dip(pt.y) - p.top();
    int direction = edge < 16 ? -1 : (edge > p.shown() * p.line() - 16 ? 1 : 0);
    int next = std::clamp(p.first + direction, 0, p.lines() - p.shown());
    if (next != p.first) {
        p.first = next;
        p.hot = p.hit(app.dip(pt.x), app.dip(pt.y));
        p.target = p.hot.index;
        redraw();
    }
}

void mouseMove(LPARAM lp) {
    Hit hit = hitAt(lp);
    if (GetCapture() == app.window) {
        POINT pt{};
        GetCursorPos(&pt);
        int dx = pt.x - app.anchor.x, dy = pt.y - app.anchor.y;
        if (app.pressed.action == Action::header && !p.locked) {
            app.moving = true;
            app.pos = {app.start.x + dx, app.start.y + dy};
            SetWindowPos(app.window, nullptr, app.pos.x, app.pos.y, 0, 0,
                         SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
            return;
        }
        if (app.pressed.action == Action::grip) {
            p.width = std::clamp(app.anchorWidth + app.dip(dx), 360, 3000);
            app.maxRows =
                std::clamp((app.anchorHeight + app.dip(dy) - p.top() - 71 + p.line() / 2) / p.line(), 2, 120);
            layout();
            return;
        }
        if (app.pressed.action == Action::row && (p.dragging >= 0 || std::abs(dy) >= app.px(5))) {
            int index = p.rowAt(p.first + std::clamp((app.dip(GET_Y_LPARAM(lp)) - p.top()) / p.line(),
                                                   0, p.shown() - 1));
            if (p.target != index) {
                if (p.dragging < 0 && p.shown() < p.lines())
                    SetTimer(app.window, 2, 115, nullptr);
                p.dragging = app.pressed.index;
                p.target = index;
                redraw();
            }
        }
    }
    if (!(hit == p.hot)) {
        p.hot = hit;
        redraw();
    }
    TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, app.window, 0};
    TrackMouseEvent(&track);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == shellReady) {
        attach();
        tray(NIM_ADD);
        return 0;
    }
    switch (msg) {
    case WM_WINDOWPOSCHANGING: {
        auto *pos = reinterpret_cast<WINDOWPOS *>(lp);
        if (!(pos->flags & SWP_NOZORDER))
            pos->hwndInsertAfter = HWND_BOTTOM;
        break;
    }
    case WM_SYSCOMMAND:
        if ((wp & 0xfff0) == SC_MINIMIZE || (wp & 0xfff0) == SC_MAXIMIZE)
            return 0;
        break;
    case WM_TIMER:
        if (wp == 1)
            attach();
        if (wp == 2)
            dragScroll();
        return 0;
    case kReload:
        reload();
        if (wp)
            ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        return 0;
    case kFinish:
        if (app.edit && app.edit == reinterpret_cast<HWND>(lp))
            finishEdit(wp != 0);
        return 0;
    case kTray:
        if (!IsWindowEnabled(hwnd)) return 0;
        if (lp == WM_RBUTTONUP)
            menu(-1);
        if (lp == WM_LBUTTONUP)
            ShowWindow(hwnd, IsWindowVisible(hwnd) ? SW_HIDE : SW_SHOWNOACTIVATE);
        return 0;
    case WM_SETTINGCHANGE:
        if (app.window && p.language == Language::system)
            applyLanguage();
        [[fallthrough]];
    case WM_DISPLAYCHANGE:
    case WM_DPICHANGED:
        if (app.window && !app.moving)
            layout();
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd, &ps);
        if (app.window)
            draw();
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            auto a = p.hot.action;
            auto cursor = IDC_HAND;
            if (a == Action::grip)
                cursor = IDC_SIZENWSE;
            if (a == Action::header || a == Action::row || a == Action::none)
                cursor = IDC_ARROW;
            if ((a == Action::header && !p.locked) || p.dragging >= 0)
                cursor = IDC_SIZEALL;
            SetCursor(LoadCursorW(nullptr, cursor));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN: {
        if (app.edit) {
            finishEdit(true);
            return 0;
        }
        SetFocus(hwnd);
        app.pressed = hitAt(lp);
        app.start = app.pos;
        app.anchorWidth = p.width;
        app.anchorHeight = p.height();
        GetCursorPos(&app.anchor);
        SetCapture(hwnd);
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        Hit h = hitAt(lp);
        if (h.action == Action::row)
            beginEdit(h.index);
        return 0;
    }
    case WM_MOUSEMOVE:
        mouseMove(lp);
        return 0;
    case WM_MOUSELEAVE:
        p.hot = {};
        redraw();
        return 0;
    case WM_LBUTTONUP: {
        if (GetCapture() != hwnd)
            return 0;
        Hit h = app.pressed;
        int from = p.dragging, to = p.target;
        ReleaseCapture();
        if (h.action == Action::header || h.action == Action::grip) {
            layout();
            saveSettings();
        } else if (from >= 0) {
            if (hitAt(lp).index >= 0)
                reorder(from, to);
        } else if (h == hitAt(lp)) {
            if (h.action == Action::more)
                menu(-1);
            else
                act(h);
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        KillTimer(hwnd, 2);
        app.pressed = {};
        app.moving = false;
        p.dragging = p.target = -1;
        redraw();
        return 0;
    case WM_MOUSEWHEEL: {
        if (app.edit || GetCapture() == hwnd)
            return 0;
        app.wheel += GET_WHEEL_DELTA_WPARAM(wp);
        int ticks = app.wheel / WHEEL_DELTA;
        if (!ticks)
            return 0;
        app.wheel %= WHEEL_DELTA;
        if (GET_KEYSTATE_WPARAM(wp) & MK_CONTROL) {
            p.theme.font = std::clamp(p.theme.font + 2 * ticks, Theme::minFont, Theme::maxFont);
            layout();
            saveSettings();
        } else {
            p.first = std::clamp(p.first - 3 * ticks, 0, p.lines() - p.shown());
            p.hot = {};
            p.selected = -1;
            redraw();
        }
        return 0;
    }
    case WM_RBUTTONUP:
        if (GetCapture() != hwnd)
            menu(hitAt(lp).index);
        return 0;
    case WM_KEYDOWN:
        keyDown(wp);
        return 0;
    case WM_CLOSE:
        if (finishEdit(true))
            DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        tray(NIM_DELETE);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int run(HINSTANCE instance, PWSTR args) {
    app.instance = instance;
    std::wstring cmd = args;
    // Alternate storage for portable use and isolated UI tests.
    fs::path dir;
    bool custom = cmd.rfind(L"--data ", 0) == 0;
    if (custom) {
        auto s = trim(cmd.substr(7));
        if (s.size() > 1 && s.front() == L'"' && s.back() == L'"')
            s = s.substr(1, s.size() - 2);
        dir = fs::absolute(s);
        app.customData = dir;
    } else
        dir = dataDirectory();
    fs::create_directories(dir);
    app.ini = dir / L"settings.ini";
    p.loadPreferences(app.ini);
    app.store.path = dir / L"board.md";
    fs::path legacy;
    if (!custom && !fs::exists(app.store.path))
        legacy = legacyDirectory();
    p.board = app.store.open(legacy);
    loadSettings();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.lpszClassName = kClass;
    if (!RegisterClassExW(&wc))
        return 1;
    wc.lpfnWndProc = EditorProc;
    wc.lpszClassName = L"DesktopTodoBoard.Input";
    if (!RegisterClassExW(&wc))
        return 1;
    app.window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_LAYERED, kClass, p.tr(label::title), WS_POPUP, app.pos.x,
                                 app.pos.y, 1, 1, nullptr, nullptr, instance, nullptr);
    if (!app.window)
        return 1;
    attach();
    layout();
    if (!draw())
        return 1;
    ShowWindow(app.window, SW_SHOWNOACTIVATE);
    tray(NIM_ADD);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return int(msg.wParam);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR args, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HANDLE lock = CreateMutexW(nullptr, FALSE, L"Local\\DesktopTodoBoard.SingleInstance");
    if (!lock)
        return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (auto hwnd = FindWindowW(kClass, nullptr))
            PostMessageW(hwnd, kReload, wcscmp(args, L"--reload") != 0, 0);
        CloseHandle(lock);
        return 0;
    }
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token{};
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok)
        return 1;
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int result = 1;
    try {
        result = run(instance, args);
    } catch (const std::exception &) {
        MessageBoxW(nullptr,
                    p.tr(label::openError),
                    p.tr(label::title), MB_ICONERROR);
    }
    if (SUCCEEDED(com)) CoUninitialize();
    Gdiplus::GdiplusShutdown(token);
    CloseHandle(lock);
    return result;
}
