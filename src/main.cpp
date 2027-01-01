// Adapted from LightSticker (LICENSE). Desktop ownership follows DeskNote
// (LICENSE-DeskNote). By default the panel sits between the wallpaper and apps.
#include "panel.h"
#include "dialogs.h"
#include "updates.h"
#include "dav.h"
#include <windowsx.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
constexpr wchar_t kClass[] = L"DesktopTodoBoard.Main";
constexpr UINT kTray = WM_APP + 1, kFinish = WM_APP + 2, kReload = WM_APP + 3, kQuickAdd = WM_APP + 4;
constexpr UINT kCheckRaise = WM_APP + 5;
constexpr UINT_PTR kAttachTimer = 1, kScrollTimer = 2, kDockTimer = 3, kUpdateTimer = 4;
constexpr UINT_PTR kDavTimer = 5;
const UINT shellReady = RegisterWindowMessageW(L"TaskbarCreated");

struct Application {
    Panel panel;
    Store store;
    updates::Service updater;
    syncboard::Service dav;
    fs::path ini, customData;
    HWND window{}, editor{}, edit{};
    WORD registeredKey{}, registeredRaise{};
    bool temporary = false, previouslyHidden = false, deactivated = false;
    HWND previousForeground{};
    DockSlide slide;
    UINT dockInterval = 0;
    HBITMAP slideImage{};
    bool quick = false;
    HWND previousWindow{};
    RECT quickArea{};
    int quickDpi = 96;
    int editorPx(int value) const { return MulDiv(value, quick ? quickDpi : dpi, 96); }
    HFONT font{};
    HINSTANCE instance{};
    int editing = -1, maxRows = 24, dpi = 96, wheel = 0;
    POINT pos{}, anchor{}, start{};
    Hit pressed;
    int anchorWidth{}, anchorHeight{};
    bool composing = false, finishing = false, moving = false, menuOpen = false;
    int px(int value) const { return MulDiv(value, dpi, 96); }
    int dip(int value) const { return MulDiv(value, 96, dpi); }
    SIZE size() const { return {px(panel.width), px(panel.height())}; }
    bool onTop() const { return temporary || panel.modes.alwaysOnTop || panel.modes.edge != DockEdge::none; }
    bool transparent() const { return panel.modes.clickThrough && !temporary; }
    bool busy() const { return edit || finishing || menuOpen || GetCapture() == window || !IsWindowEnabled(window); }
} app;
Panel &p = app.panel;

bool applyHotkey(WORD &registered, WORD key) {
    if (registered == key) return true;
    if (key) {
        if (key == app.registeredKey || key == app.registeredRaise) return false;
        BYTE vk = LOBYTE(key), flags = HIBYTE(key);
        if (!vk || vk == VK_F12 || (flags & ~(HOTKEYF_CONTROL | HOTKEYF_ALT | HOTKEYF_SHIFT | HOTKEYF_EXT)))
            return false;
        UINT mods = MOD_NOREPEAT;
        if (flags & HOTKEYF_CONTROL) mods |= MOD_CONTROL;
        if (flags & HOTKEYF_ALT) mods |= MOD_ALT;
        if (flags & HOTKEYF_SHIFT) mods |= MOD_SHIFT;
        if (!(mods & (MOD_CONTROL | MOD_ALT)) && (vk < VK_F1 || vk > VK_F24)) return false;
        // Reserve the new combination first so a conflict leaves the old shortcut working.
        if (!RegisterHotKey(app.window, key, mods, vk)) return false;
    }
    if (registered) UnregisterHotKey(app.window, registered);
    registered = key;
    return true;
}

bool applyQuickKey(WORD key) { return applyHotkey(app.registeredKey, key); }
bool applyRaiseKey(WORD key) { return applyHotkey(app.registeredRaise, key); }

void tray(DWORD op, const label::Text *failedShortcut = nullptr) {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.uID = 1;
    n.hWnd = app.window;
    n.uFlags = NIF_MESSAGE | NIF_TIP | NIF_ICON;
    n.uCallbackMessage = kTray;
    n.hIcon = LoadIconW(app.instance, MAKEINTRESOURCEW(1));
    wcscpy_s(n.szTip, p.tr(p.modes.clickThrough ? label::clickTip : label::tip));
    if (failedShortcut) {
        n.uFlags |= NIF_INFO;
        n.dwInfoFlags = NIIF_WARNING;
        wcscpy_s(n.szInfoTitle, p.tr(*failedShortcut));
        wcscpy_s(n.szInfo, p.tr(label::keyError));
    }
    Shell_NotifyIconW(op, &n);
}

void updateDockTimer() {
    bool active = p.modes.edge != DockEdge::none && !app.temporary && IsWindowVisible(app.window);
    UINT interval = active ? (app.slide.moving() ? 15 : 80) : 0;
    if (interval == app.dockInterval) return;
    if (interval) SetTimer(app.window, kDockTimer, interval, nullptr);
    else KillTimer(app.window, kDockTimer);
    app.dockInterval = interval;
}

void applyWindowModes() {
    // A topmost panel must be independent of Explorer's desktop window.
    bool top = app.onTop();
    HWND shell = top ? nullptr : FindWindowW(L"Progman", nullptr);
    if (!top && !shell) SetTimer(app.window, kAttachTimer, 2000, nullptr);
    else KillTimer(app.window, kAttachTimer);
    if (GetWindow(app.window, GW_OWNER) != shell)
        SetWindowLongPtrW(app.window, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(shell));
    auto style = GetWindowLongPtrW(app.window, GWL_EXSTYLE);
    auto next = app.transparent() ? style | WS_EX_TRANSPARENT : style & ~LONG_PTR(WS_EX_TRANSPARENT);
    if (next != style) {
        SetWindowLongPtrW(app.window, GWL_EXSTYLE, next);
        p.hot = {};
    }
    SetWindowPos(app.window, top ? HWND_TOPMOST : HWND_BOTTOM, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    updateDockTimer();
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
    put(L"Workspace", p.spaces.active);
    put(L"ShowArrows", p.showArrows);
    put(L"ShowEdit", p.showEdit);
    put(L"ConfirmDelete", p.confirmDelete);
}

RECT workArea(HMONITOR monitor, int &dpi) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(monitor, &info);
    UINT x = 96, y = 96;
    if (SUCCEEDED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &x, &y)))
        dpi = int(x);
    return info.rcWork;
}

RECT workArea(POINT pos) {
    return workArea(MonitorFromPoint(pos, MONITOR_DEFAULTTONEAREST), app.dpi);
}

void loadSettings(bool reset = false) {
    auto get = [reset](LPCWSTR key, int fallback) {
        return reset ? fallback : int(GetPrivateProfileIntW(L"Panel", key, fallback, app.ini.c_str()));
    };
    const RECT area = workArea({0, 0});
    p.width = std::clamp(get(L"Width", 1000), 360, 3000);
    p.locked = get(L"Locked", 0) != 0;
    p.compact = get(L"Compact", 0) != 0;
    if (reset) {
        p.collapsed = Preferences::defaultCollapsed;
        p.modes = {};
    }
    if (!reset)
        p.spaces.active = std::clamp(get(L"Workspace", 0), 0, p.spaces.size() - 1);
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
    if (app.slideImage) DeleteObject(std::exchange(app.slideImage, nullptr));
    InvalidateRect(app.window, nullptr, FALSE);
}

bool draw() {
    SIZE size = app.size();
    const auto &range = p.modes.range;
    auto frame = app.slide.frame(app.pos, size, p.modes.edge, app.px(range.strip), range.lengthPercent);
    if (app.slide.folded()) {
        size = frame.size;
        if (app.slideImage) DeleteObject(std::exchange(app.slideImage, nullptr));
    }
    BITMAPINFO info{};
    auto &h = info.bmiHeader;
    h.biSize = sizeof(h);
    h.biWidth = size.cx;
    h.biHeight = -size.cy;
    h.biPlanes = 1;
    h.biBitCount = 32;
    HDC dc = CreateCompatibleDC(nullptr);
    void *pixels = nullptr;
    // During a slide only the crop changes. Reuse the rendered task list.
    HBITMAP surface = std::exchange(app.slideImage, nullptr);
    if (!surface) surface = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    bool ok = false;
    if (surface && dc) {
        if (pixels) {
            if (app.slide.folded()) p.paintEdge(pixels, size.cx, size.cy, app.dpi / 96.f);
            else p.paint(pixels, size.cx, size.cy, app.dpi / 96.f);
        }
        HGDIOBJ previous = SelectObject(dc, surface);
        BLENDFUNCTION alpha{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        ok = UpdateLayeredWindow(app.window, nullptr, &frame.pos, &frame.size, dc, &frame.source,
                                 0, &alpha, ULW_ALPHA) != 0;
        SelectObject(dc, previous);
    }
    if (ok && app.slide.moving() && !app.slide.folded()) app.slideImage = surface;
    else DeleteObject(surface);
    DeleteDC(dc);
    return ok;
}

void expandDock() {
    bool clipped = !app.slide.open();
    app.slide = {};
    if (clipped) {
        // An obscured window may not receive WM_PAINT until it is uncovered.
        // Restore the layered window's full bounds before changing its Z order.
        redraw();
        draw();
    }
}

void layoutAt(POINT monitorPoint, bool snap) {
    auto area = workArea(monitorPoint);
    p.width = std::min(p.width, std::max(360, app.dip(area.right - area.left)));
    p.capacity = std::clamp((app.dip(area.bottom - area.top) - p.top() - 72) / p.line(), 1, app.maxRows);
    p.first = std::clamp(p.first, 0, p.lines() - p.shown());
    if (snap)
        p.modes.edge = p.modes.edgeMode ? nearestEdge(area, app.pos, app.size(), app.px(28)) : DockEdge::none;
    app.pos = fitPanel(area, app.pos, app.size(), p.modes.edge);
    if (snap) {
        expandDock();
        applyWindowModes();
    }
    redraw();
}

void layout() { layoutAt(app.pos, false); }

void pollDock() {
    if (!app.dockInterval) return;
    if (app.busy()) {
        app.slide.pause();
        return;
    }
    POINT cursor{};
    RECT panel{};
    if (!GetCursorPos(&cursor)) return;
    if (app.slide.folded()) {
        // Detect hover beyond the thin visible strip without intercepting clicks there.
        const auto &range = p.modes.range;
        panel = dockBand(app.pos, app.size(), p.modes.edge, app.px(range.depth), range.lengthPercent);
    } else if (!GetWindowRect(app.window, &panel)) return;
    if (app.slide.tick(GetTickCount64(), PtInRect(&panel, cursor) != FALSE)) {
        p.hot = {};
        draw();
        updateDockTimer();
    }
}

void showPanel(bool visible) {
    if (visible) expandDock();
    redraw();
    ShowWindow(app.window, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
    updateDockTimer();
}

void endTemporary(bool restoreFocus) {
    if (!app.temporary) return;
    app.temporary = false;
    if (restoreFocus && GetForegroundWindow() == app.window && IsWindow(app.previousForeground))
        SetForegroundWindow(app.previousForeground);
    if (app.previouslyHidden) showPanel(false);
    applyWindowModes();
    redraw();
}

void checkDeactivation() {
    // Let the current capture, menu command or edit finish before hiding its owner.
    if (app.temporary && app.deactivated) PostMessageW(app.window, kCheckRaise, 0, 0);
}

void toggleTemporary() {
    if (app.busy()) return;
    if (app.temporary) {
        endTemporary(true);
        return;
    }
    app.previousForeground = GetForegroundWindow();
    app.previouslyHidden = !IsWindowVisible(app.window);
    app.deactivated = false;
    app.temporary = true;
    applyWindowModes();
    showPanel(true);
    SetForegroundWindow(app.window);
    SetFocus(app.window);
}

void togglePanel() {
    bool show = !IsWindowVisible(app.window);
    endTemporary(false);
    showPanel(show);
}

void scheduleDav(UINT delay) {
    KillTimer(app.window, kDavTimer);
    if (app.dav.busy() || app.dav.automatic()) SetTimer(app.window, kDavTimer, delay, nullptr);
}

void localChange() {
    if (app.dav.busy()) app.dav.dirty = true;
    else scheduleDav(8000);
}

void runDav(bool manual = false) {
    auto &dav = app.dav;
    if (app.busy() || (dav.busy() && !dav.ready())) return;
    KillTimer(app.window, kDavTimer);
    if (!dav.busy() && !manual && !dav.automatic()) return;
    bool notify = dav.busy() ? dav.manual : manual;
    try {
        if (!dav.busy()) {
            if (readFile(app.store.path) != app.store.snapshot) throw std::runtime_error("external edit");
            dav.start(p.spaces, manual);
            scheduleDav(250);
            return;
        }
        syncboard::Result stats;
        if (dav.finish(app.store, p.spaces, stats)) {
            p.selected = -1;
            p.hot = {};
            p.sync();
            layout();
            saveSettings();
        }
        if (!stats.cacheSaved) throw std::runtime_error("sync cache");
        SYSTEMTIME now{};
        GetLocalTime(&now);
        wchar_t summary[160]{};
        swprintf_s(summary, L"%02u:%02u  %s   ↑ %zu B   ↓ %zu B", now.wHour, now.wMinute, p.tr(label::davOk),
                   stats.uploaded, stats.downloaded);
        dav.status = summary;
    } catch (const syncboard::Error &e) {
        ++dav.failures;
        dav.status = p.tr(e.code == 401 || e.code == 403 ? label::davAuth :
                          e.code == 428 ? label::davNoTag : label::davError);
        if (e.code) dav.status += L"  HTTP " + std::to_wstring(e.code);
    } catch (const std::exception &) {
        ++dav.failures;
        dav.status = p.tr(label::davDataError);
    }
    if (notify)
        MessageBoxW(app.window, dav.status.c_str(), p.tr(label::dav), dav.failures ? MB_ICONWARNING : MB_ICONINFORMATION);
    scheduleDav(dav.failures ? 30000u << std::min(5, dav.failures - 1) : dav.dirty ? 8000u : 300000u);
}

bool commit(Workspaces next, int select) {
    try {
        app.store.save(next);
    } catch (const std::exception &) {
        MessageBoxW(app.editor ? app.editor : app.window,
                    p.tr(label::saveError),
                    p.tr(label::title), MB_OK | MB_ICONWARNING);
        return false;
    }
    bool changed = next.active != p.spaces.active || next.size() != p.spaces.size();
    p.spaces = std::move(next);
    localChange();
    if (changed) {
        p.first = 0;
        saveSettings();
    }
    p.sync();
    layout();
    if (select >= 0)
        p.reveal(select);
    else
        p.selected = -1;
    return true;
}

void reload() {
    // Popup commands refer to row and workspace indices from when the menu opened.
    if (app.busy())
        return;
    try {
        auto next = app.store.reload();
        int index = next.find(p.board().name);
        if (index < 0) p.first = 0;
        next.active = std::max(0, index);
        bool changed = next.active != p.spaces.active;
        p.spaces = std::move(next);
        localChange();
        if (changed) saveSettings();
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
            auto next = p.spaces;
            int task;
            if (app.editing < 0) {
                task = int(next.current().tasks.size());
                next.current().tasks.push_back({s});
            } else {
                task = p.rows[app.editing];
                next.current().tasks[task].text = s;
            }
            int previousTask = p.selected >= 0 ? p.rows[p.selected] : -1;
            if (!commit(std::move(next), -1)) {
                app.finishing = false;
                SetFocus(app.edit);
                return false;
            }
            if (app.quick) p.selected = p.rowOf(previousTask);
            else if (int row = p.rowOf(task); row >= 0) p.reveal(row);
        }
    }
    if (app.quick && GetForegroundWindow() == app.editor && IsWindow(app.previousWindow))
        SetForegroundWindow(app.previousWindow);
    app.edit = nullptr;
    DestroyWindow(std::exchange(app.editor, nullptr));
    DeleteObject(std::exchange(app.font, nullptr));
    app.quick = app.composing = app.finishing = false;
    checkDeactivation();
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
    if (app.quick) {
        RECT area = app.quickArea;
        int w = std::min<int>(app.editorPx(480), area.right - area.left);
        int h = app.editorPx(49 + 28 * std::clamp(lines, 1, 6));
        int x = area.left + (area.right - area.left - w) / 2;
        int y = area.top + (area.bottom - area.top - h) / 3;
        MoveWindow(app.editor, x, y, w, h, TRUE);
        MoveWindow(app.edit, app.editorPx(16), app.editorPx(36), w - app.editorPx(32), h - app.editorPx(44), TRUE);
        SendMessageW(app.edit, EM_SCROLLCARET, 0, 0);
        return;
    }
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
        if (app.quick) {
            HFONT font = CreateFontW(-app.editorPx(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
            auto old = SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, Theme::colorRef(p.theme.foreground));
            RECT hint{rect.right - app.editorPx(222), 0, rect.right - app.editorPx(16), app.editorPx(34)};
            DrawTextW(dc, p.tr(label::quickHint), -1, &hint, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
            RECT title{app.editorPx(16), 0, hint.left - app.editorPx(6), hint.bottom};
            SetTextColor(dc, Theme::colorRef(p.theme.accent));
            auto caption = std::wstring(p.tr(label::quickAdd)) + L"  ·  " + p.board().name;
            DrawTextW(dc, caption.c_str(), -1, &title, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(dc, old);
            DeleteObject(font);
        }
        rect.top = rect.bottom - app.editorPx(2);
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

// Keep the native caret, selection and IME outside the layered surface.
// Quick add is unowned so it also works when the desktop panel is hidden.
void beginEdit(int index, bool quick = false) {
    if (app.edit || index >= p.count())
        return;
    if (index >= 0)
        p.reveal(index);
    app.editing = index;
    int y = index < 0 ? p.bottom() + 6 : p.rowY(index);
    int h = app.px(index < 0 ? 49 : p.line()), w = app.px(p.width - 78);
    if (quick) {
        app.previousWindow = GetForegroundWindow();
        app.quickArea = workArea(MonitorFromWindow(app.previousWindow, MONITOR_DEFAULTTOPRIMARY), app.quickDpi);
    }
    app.editor = CreateWindowExW(WS_EX_TOOLWINDOW | (quick ? WS_EX_TOPMOST : 0),
                                 L"DesktopTodoBoard.Input", p.tr(quick ? label::quickAdd : label::editTitle),
                                 WS_POPUP | WS_CLIPCHILDREN, app.pos.x + app.px(55), app.pos.y + app.px(y), w,
                                 h, quick ? nullptr : app.window, nullptr, app.instance, nullptr);
    if (!app.editor)
        return;
    auto text = index < 0 ? L"" : p.board().tasks[p.rows[index]].text.c_str();
    app.edit = CreateWindowExW(0, L"EDIT", text, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL |
                               ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, 0, 0, w, h, app.editor, nullptr,
                               app.instance, nullptr);
    if (!app.edit) {
        DestroyWindow(std::exchange(app.editor, nullptr));
        return;
    }
    app.quick = quick;
    LOGFONTW lf{};
    lf.lfHeight = -app.editorPx(quick ? 20 : p.theme.font);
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
    if (quick) SetForegroundWindow(app.editor);
    SetFocus(app.edit);
    redraw();
}

void quickAdd() {
    if (app.finishing || app.menuOpen || GetCapture() == app.window || !IsWindowEnabled(app.window)) return;
    if (!app.edit) beginEdit(-1, true);
    else if (app.quick && IsWindowEnabled(app.editor)) {
        SetForegroundWindow(app.editor);
        SetFocus(app.edit);
    }
}

void reorder(int from, int to) {
    if (!p.sameGroup(from, to) || from == to)
        return;
    auto next = p.spaces;
    next.current().move(p.rows[from], p.rows[to]);
    commit(std::move(next), to);
}

void switchWorkspace(int index) {
    if (index == p.spaces.active || index < 0 || index >= p.spaces.size()) return;
    p.spaces.active = index;
    p.first = 0;
    p.selected = -1;
    p.sync();
    layout();
    saveSettings();
}

void appendWorkspaces(HMENU menu, int firstId, bool destinations) {
    for (int i = 0; i < p.spaces.size(); ++i) {
        if (destinations && i == p.spaces.active) continue;
        std::wstring title;
        for (wchar_t ch : p.spaces.boards[i].name) {
            if (ch == L'&') title += L'&';
            title += ch;
        }
        AppendMenuW(menu, MF_STRING, firstId + i, title.c_str());
    }
    if (!destinations)
        CheckMenuRadioItem(menu, firstId, firstId + p.spaces.size() - 1, firstId + p.spaces.active, MF_BYCOMMAND);
}

void workspaceMenu() {
    enum { Create = 1, Rename, Delete, FirstWorkspace };
    HMENU menu = CreatePopupMenu();
    appendWorkspaces(menu, FirstWorkspace, false);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, Create, p.tr(label::newWorkspace));
    AppendMenuW(menu, MF_STRING, Rename, p.tr(label::renameWorkspace));
    AppendMenuW(menu, p.spaces.size() == 1 ? MF_GRAYED : MF_STRING, Delete, p.tr(label::deleteWorkspace));
    int x = app.pos.x + app.px(p.spinnerLeft() + p.spinnerWidth() / 2);
    int y = app.pos.y + app.px(p.bottom() + 10);
    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_CENTERALIGN | TPM_BOTTOMALIGN,
                            x, y, 0, app.window, nullptr);
    DestroyMenu(menu);
    if (!id) return;
    if (id >= FirstWorkspace) {
        switchWorkspace(id - FirstWorkspace);
        return;
    }
    auto next = p.spaces;
    if (id == Delete) {
        auto prompt = next.current().name + L"\n\n" + p.tr(label::deleteWorkspacePrompt);
        if (MessageBoxW(app.window, prompt.c_str(), p.tr(label::deleteWorkspace),
                        MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) return;
        next.removeCurrent();
    } else if (!editWorkspace(app.window, p, next, id == Create)) return;
    commit(std::move(next), -1);
}

void act(Hit hit) {
    int i = hit.index;
    if (i >= p.count())
        return;
    switch (hit.action) {
    case Action::previous:
    case Action::next: {
        int step = hit.action == Action::next ? 1 : -1;
        switchWorkspace((p.spaces.active + step + p.spaces.size()) % p.spaces.size());
        break;
    }
    case Action::workspace:
        workspaceMenu();
        break;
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
    case Action::pin:
    case Action::planning:
    case Action::remove: {
        if (i < 0)
            break;
        auto next = p.spaces;
        auto &b = next.current();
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
            commit(std::move(next), i);
        } else {
            if (hit.action == Action::pin) {
                auto &t = b.tasks[task];
                if (t.done) break;
                t.pinned = !t.pinned;
            } else if (hit.action == Action::planning) {
                auto &t = b.tasks[task];
                if (t.done || t.pinned) break;
                t.unplanned = !t.unplanned;
            } else b.toggle(task);
            if (commit(std::move(next), -1)) {
                int row = p.rowOf(task);
                p.reveal(row >= 0 ? row : i);
            }
        }
        break;
    }
    case Action::section:
    case Action::filter: {
        p.toggleSection(hit.action == Action::filter ? Group::completed : hit.group);
        layout();
        saveSettings();
        break;
    }
    case Action::restore:
        if (!p.board().trash.empty()) {
            auto next = p.spaces;
            auto &b = next.current();
            b.restore();
            if (commit(std::move(next), -1)) {
                int row = p.rowOf(int(p.board().tasks.size()) - 1);
                if (row >= 0) p.reveal(row);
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

std::wstring shortcutName(WORD key) {
    BYTE flags = HIBYTE(key);
    std::wstring result;
    if (flags & HOTKEYF_CONTROL) result += L"Ctrl+";
    if (flags & HOTKEYF_ALT) result += L"Alt+";
    if (flags & HOTKEYF_SHIFT) result += L"Shift+";
    LONG scan = LONG(MapVirtualKeyW(LOBYTE(key), MAPVK_VK_TO_VSC) << 16);
    if (flags & HOTKEYF_EXT) scan |= 1 << 24;
    wchar_t name[64]{};
    if (!GetKeyNameTextW(scan, name, int(std::size(name)))) return {};
    return result + name;
}

void scheduleUpdates(bool startup = false) {
    auto interval = app.updater.nextInterval();
    if (interval) SetTimer(app.window, kUpdateTimer, startup ? 20000 : interval, nullptr);
    else KillTimer(app.window, kUpdateTimer);
}

void checkUpdates(bool manual) {
    if (app.busy()) return;
    KillTimer(app.window, kUpdateTimer);
    if (app.updater.check(app.window, p.language, app.customData, manual)) {
        DestroyWindow(app.window);
        return;
    }
    scheduleUpdates();
}

void menu(int i) {
    if (app.edit && !finishEdit(true))
        return;
    enum Command {
        Add = 1, Edit, Remove, Restore, Filter, Pin, Planning, Arrows, EditButton, ConfirmDelete,
        Lock, Compact, Reset, Folder, Licenses, Reload, Exit, Toggle, Startup, Appearance, Hotkey,
        About, Website, AlwaysOnTop, ClickThrough, EdgeMode, EdgeRange, RaiseKey,
        System, Simplified, Traditional, English, CheckNow, Weekly, Daily, Manual, SyncNow, SyncSettings,
        FirstDestination
    };
    HMENU m = CreatePopupMenu();
    auto item = [&](Command cmd, const label::Text &text, bool checked = false, bool enabled = true) {
        AppendMenuW(m, MF_STRING | (checked ? MF_CHECKED : 0) | (enabled ? 0 : MF_GRAYED), cmd, p.tr(text));
    };
    auto divider = [&] { AppendMenuW(m, MF_SEPARATOR, 0, nullptr); };
    if (i >= 0 && i < p.count()) {
        item(Edit, label::edit);
        const auto &task = p.board().tasks[p.rows[i]];
        if (!task.done) {
            item(Pin, task.pinned ? label::unpin : label::pin);
            if (!task.pinned) item(Planning, task.unplanned ? label::plan : label::unplan);
        }
        if (p.spaces.size() > 1) {
            HMENU destinations = CreatePopupMenu();
            appendWorkspaces(destinations, FirstDestination, true);
            AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(destinations), p.tr(label::moveWorkspace));
        }
        item(Remove, label::remove);
        divider();
    }
    auto add = std::wstring(p.tr(label::add)) + L"\tCtrl+N";
    AppendMenuW(m, MF_STRING, Add, add.c_str());
    item(Restore, label::restore, false, !p.board().trash.empty());
    item(Filter, p.folded(Group::completed) ? label::show : label::hide);
    HMENU options = CreatePopupMenu();
    AppendMenuW(options, p.showArrows ? MF_CHECKED : 0, Arrows, p.tr(label::arrows));
    AppendMenuW(options, p.showEdit ? MF_CHECKED : 0, EditButton, p.tr(label::editButton));
    AppendMenuW(options, p.confirmDelete ? MF_CHECKED : 0, ConfirmDelete, p.tr(label::confirmDelete));
    AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(options), p.tr(label::options));
    divider();
    item(AlwaysOnTop, label::alwaysOnTop, p.modes.alwaysOnTop);
    item(ClickThrough, label::clickThrough, p.modes.clickThrough);
    item(EdgeMode, label::edgeMode, p.modes.edgeMode);
    item(EdgeRange, label::edgeRange);
    item(Compact, label::compact, p.compact);
    item(Lock, label::lock, p.locked);
    item(Reset, label::reset);
    divider();
    auto shortcut = startupShortcut();
    bool enabled = !shortcut.empty() && GetFileAttributesW(shortcut.c_str()) != INVALID_FILE_ATTRIBUTES;
    item(Startup, label::startup, enabled);
    item(Hotkey, label::hotkey, app.registeredKey != 0);
    std::wstring raise = p.tr(label::raiseHotkey);
    if (app.registeredRaise) raise += L"\t" + shortcutName(app.registeredRaise);
    AppendMenuW(m, app.registeredRaise ? MF_CHECKED : MF_STRING, RaiseKey, raise.c_str());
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
    auto &dav = app.dav;
    HMENU syncMenu = CreatePopupMenu();
    if (!dav.status.empty() || !dav.account.configured())
        AppendMenuW(syncMenu, MF_GRAYED, 0, dav.status.empty() ? p.tr(label::davIdle) : dav.status.c_str());
    AppendMenuW(syncMenu, !dav.busy() && dav.account.configured() ? MF_STRING : MF_GRAYED, SyncNow,
                p.tr(dav.busy() ? label::davBusy : label::davNow));
    AppendMenuW(syncMenu, dav.busy() ? MF_GRAYED : MF_STRING, SyncSettings, p.tr(label::davSettings));
    AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(syncMenu), p.tr(label::dav));
    item(CheckNow, label::checkNow);
    HMENU frequency = CreatePopupMenu();
    AppendMenuW(frequency, MF_STRING, Weekly, p.tr(label::weekly));
    AppendMenuW(frequency, MF_STRING, Daily, p.tr(label::daily));
    AppendMenuW(frequency, MF_STRING, Manual, p.tr(label::manual));
    CheckMenuRadioItem(frequency, Weekly, Manual, Weekly + UINT(app.updater.frequency()), MF_BYCOMMAND);
    AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(frequency), p.tr(label::frequency));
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
    if (id >= FirstDestination && i >= 0 && i < p.count()) {
        auto next = p.spaces;
        next.transfer(p.rows[i], id - FirstDestination);
        commit(std::move(next), i);
        return;
    }
    switch (id) {
    case SyncSettings:
        if (editDav(app.window, p, dav)) {
            if (dav.account.configured()) runDav(true);
            else KillTimer(app.window, kDavTimer);
        }
        return;
    case SyncNow:
        runDav(true);
        return;
    case CheckNow:
        checkUpdates(true);
        return;
    case Weekly:
    case Daily:
    case Manual:
        app.updater.setFrequency(app.window, p.language, updates::Frequency(id - Weekly));
        scheduleUpdates();
        return;
    case Hotkey:
        if (editHotkey(app.window, p, applyQuickKey)) saveSettings();
        return;
    case RaiseKey:
        if (editHotkey(app.window, p, applyRaiseKey, true)) saveSettings();
        return;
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
        showPanel(true);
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
    case Planning:
        act({Action::planning, i});
        return;
    case Pin:
        act({Action::pin, i});
        return;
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
    case AlwaysOnTop:
        p.modes.alwaysOnTop = !p.modes.alwaysOnTop;
        app.temporary = false;
        applyWindowModes();
        break;
    case ClickThrough:
        p.modes.clickThrough = !p.modes.clickThrough;
        if (p.modes.clickThrough) app.temporary = false;
        applyWindowModes();
        tray(NIM_MODIFY);
        break;
    case EdgeMode:
        p.modes.edgeMode = !p.modes.edgeMode;
        layoutAt(app.pos, true);
        saveSettings();
        return;
    case EdgeRange:
        if (editDockRange(app.window, p)) {
            app.slide.pause();
            if (app.slide.folded()) draw();
            saveSettings();
        }
        return;
    case Compact:
        p.compact = !p.compact;
        break;
    case Lock:
        p.locked = !p.locked;
        break;
    case Reset:
        app.temporary = false;
        loadSettings(true);
        layoutAt(app.pos, true);
        tray(NIM_MODIFY);
        showPanel(true);
        saveSettings();
        return;
    case Licenses:
        showLicenses(app.window, p);
        return;
    case Folder: {
        auto dir = app.store.path.parent_path();
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(app.window, L"open", dir.c_str(), nullptr, nullptr, SW_SHOW)) <= 32)
            MessageBoxW(app.window, dir.c_str(), p.tr(label::folderError), MB_ICONWARNING);
        return;
    }
    case Reload:
        reload();
        return;
    case Exit:
        PostMessageW(app.window, WM_CLOSE, 0, 0);
        return;
    case Toggle:
        togglePanel();
        return;
    default:
        return;
    }
    layout();
    saveSettings();
}

void keyDown(WPARAM key) {
    if (app.edit || GetCapture() == app.window || app.transparent() || !app.slide.open())
        return;
    bool ctrl = GetKeyState(VK_CONTROL) < 0;
    int i = p.selected;
    if (ctrl && key == 'N')
        beginEdit(-1);
    else if (ctrl && key == VK_TAB)
        act({GetKeyState(VK_SHIFT) < 0 ? Action::previous : Action::next});
    else if (ctrl && key == 'P' && i >= 0)
        act({Action::planning, i});
    else if (ctrl && key == 'Z')
        act({Action::restore});
    else if (key == VK_F1)
        showLicenses(app.window, p);
    else if (key == VK_F5)
        reload();
    else if (key == VK_ESCAPE) {
        if (app.temporary) {
            endTemporary(true);
            return;
        }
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
                    SetTimer(app.window, kScrollTimer, 115, nullptr);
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
        applyWindowModes();
        tray(NIM_ADD);
        return 0;
    }
    switch (msg) {
    case WM_WINDOWPOSCHANGING: {
        auto *pos = reinterpret_cast<WINDOWPOS *>(lp);
        if (!app.onTop() && !(pos->flags & SWP_NOZORDER))
            pos->hwndInsertAfter = HWND_BOTTOM;
        break;
    }
    case WM_SYSCOMMAND:
        if ((wp & 0xfff0) == SC_MINIMIZE || (wp & 0xfff0) == SC_MAXIMIZE)
            return 0;
        break;
    case WM_ENTERMENULOOP:
    case WM_EXITMENULOOP:
        app.menuOpen = msg == WM_ENTERMENULOOP;
        app.slide.pause();
        if (!app.menuOpen) checkDeactivation();
        break;
    case WM_ACTIVATEAPP:
        // Switching to our editor or a modal dialog keeps the temporary pin.
        app.deactivated = !wp;
        checkDeactivation();
        break;
    case WM_ENABLE:
        if (wp) checkDeactivation();
        break;
    case kCheckRaise:
        if (app.temporary && app.deactivated && !app.busy()) endTemporary(false);
        return 0;
    case WM_TIMER:
        if (wp == kAttachTimer) applyWindowModes();
        if (wp == kScrollTimer) dragScroll();
        if (wp == kDockTimer) pollDock();
        if (wp == kUpdateTimer) checkUpdates(false);
        if (wp == kDavTimer) runDav();
        return 0;
    case WM_HOTKEY:
        if (app.registeredKey && wp == app.registeredKey) quickAdd();
        if (app.registeredRaise && wp == app.registeredRaise) toggleTemporary();
        return 0;
    case kQuickAdd:
        quickAdd();
        return 0;
    case kReload:
        reload();
        if (wp) showPanel(true);
        return 0;
    case kFinish:
        if (app.edit && app.edit == reinterpret_cast<HWND>(lp))
            finishEdit(wp != 0);
        return 0;
    case kTray:
        if (!IsWindowEnabled(hwnd)) return 0;
        if (lp == WM_RBUTTONUP)
            menu(-1);
        if (lp == WM_LBUTTONUP) togglePanel();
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
        if (!app.slide.open()) {
            showPanel(true);
            return 0;
        }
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
        if (!app.slide.open()) return 0;
        Hit h = hitAt(lp);
        if (h.action == Action::row)
            beginEdit(h.index);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (app.slide.open()) mouseMove(lp);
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
        if (h.action == Action::header || h.action == Action::grip) return 0;
        if (from >= 0) {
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
    case WM_CAPTURECHANGED: {
        KillTimer(hwnd, kScrollTimer);
        bool moved = app.moving, resized = app.pressed.action == Action::grip;
        app.pressed = {};
        app.moving = false;
        p.dragging = p.target = -1;
        if (moved || resized) {
            POINT monitorPoint = app.pos;
            if (moved) GetCursorPos(&monitorPoint);
            layoutAt(monitorPoint, moved);
            saveSettings();
        } else redraw();
        checkDeactivation();
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (app.edit || GetCapture() == hwnd || app.transparent() || !app.slide.open())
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
            menu(app.slide.open() ? hitAt(lp).index : -1);
        return 0;
    case WM_KEYDOWN:
        keyDown(wp);
        return 0;
    case WM_CLOSE:
        if (finishEdit(true))
            DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        app.dav.closing = true;
        applyQuickKey(0);
        applyRaiseKey(0);
        if (app.slideImage) DeleteObject(std::exchange(app.slideImage, nullptr));
        tray(NIM_DELETE);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int run(HINSTANCE instance, const std::wstring &cmd, bool quick, bool hidden) {
    app.instance = instance;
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
    app.updater.load(app.ini);
    app.store.path = dir / L"board.json";
    fs::path legacy;
    if (!custom && !fs::exists(app.store.path))
        legacy = legacyDirectory();
    app.store.defaultName = p.tr(label::defaultWorkspace);
    p.spaces = app.store.open(legacy);
    try {
        app.dav.open(dir);
    } catch (const std::exception &) {
        app.dav.account = {};
        app.dav.status = p.tr(label::davDataError);
    }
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
    applyWindowModes();
    layout();
    if (!draw())
        return 1;
    if (!quick && !hidden) showPanel(true);
    tray(NIM_ADD);
    if (p.quickEnabled && !applyQuickKey(p.quickKey))
        MessageBoxW(app.window, p.tr(label::keyError), p.tr(label::quickAdd), MB_ICONWARNING);
    if (p.raiseEnabled && !applyRaiseKey(p.raiseKey)) tray(NIM_MODIFY, &label::raiseHotkey);
    if (quick) quickAdd();
    scheduleUpdates(true);
    scheduleDav(3000);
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
    auto cmd = trim(args);
    bool hidden = cmd == L"--hidden" || cmd.rfind(L"--hidden ", 0) == 0;
    if (hidden) cmd = trim(cmd.substr(8));
    // Accept --quick-add on either side of the existing --data argument.
    const std::wstring flag = L"--quick-add";
    bool quick = false;
    if (cmd == flag || cmd.rfind(flag + L" ", 0) == 0) {
        quick = true;
        cmd = trim(cmd.substr(flag.size()));
    } else if (cmd.size() > flag.size() && cmd.rfind(L" " + flag) == cmd.size() - flag.size() - 1) {
        quick = true;
        cmd = trim(cmd.substr(0, cmd.size() - flag.size()));
    }
    HANDLE lock = CreateMutexW(nullptr, FALSE, L"Local\\DesktopTodoBoard.SingleInstance");
    if (!lock)
        return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (auto hwnd = FindWindowW(kClass, nullptr)) {
            if (quick) {
                DWORD pid{};
                GetWindowThreadProcessId(hwnd, &pid);
                AllowSetForegroundWindow(pid);
                PostMessageW(hwnd, kQuickAdd, 0, 0);
            } else PostMessageW(hwnd, kReload, cmd != L"--reload", 0);
        }
        CloseHandle(lock);
        return 0;
    }
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token{};
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok)
        return 1;
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES | ICC_HOTKEY_CLASS};
    InitCommonControlsEx(&controls);
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int result = 1;
    try {
        result = run(instance, cmd, quick, hidden);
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
