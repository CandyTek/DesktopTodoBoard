#include "panel.h"
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
using namespace Gdiplus;

int Panel::shown() const {
    return std::min(capacity, lines());
}
int Panel::rowAt(int offset) const {
    int i = int(std::upper_bound(ends.begin(), ends.end(), offset) - ends.begin());
    return i < count() && starts[i] <= offset ? i : -1;
}
int Panel::bottom() const {
    return top() + (lines() ? shown() * line() : 112) + 8;
}
void Panel::sync() {
    rows.clear();
    starts.clear();
    ends.clear();
    sections.clear();
    totalLines = 0;
    const auto &tasks = board().tasks;
    for (auto group : groups) {
        Section section{group, totalLines, 0};
        for (int i = 0; i < int(tasks.size()); ++i) {
            if (tasks[i].group() != group) continue;
            if (!section.count) ++totalLines;
            ++section.count;
            if (folded(group)) continue;
            rows.push_back(i);
            starts.push_back(totalLines);
            const auto &s = tasks[i].text;
            totalLines += 1 + int(std::count(s.begin(), s.end(), L'\n'));
            ends.push_back(totalLines);
        }
        if (section.count) sections.push_back(section);
    }
    first = std::clamp(first, 0, lines() - shown());
    selected = std::clamp(selected, -1, count() - 1);
    hot = {};
}
void Panel::toggleSection(Group group) {
    toggleFold(group);
    selected = -1;
    sync();
    // When the header is at the viewport edge, bring the first task into view too.
    if (folded(group)) return;
    for (const auto &section : sections) {
        if (section.group != group) continue;
        if (section.offset < first || section.offset >= first + shown())
            first = std::min(section.offset, lines() - shown());
        if (section.offset + 1 >= first + shown()) ++first;
        break;
    }
}
void Panel::reveal(int i) {
    selected = std::clamp(i, 0, std::max(count() - 1, 0));
    if (!count()) {
        selected = -1;
        return;
    }
    int start = starts[selected];
    if (!sameGroup(selected - 1, selected) && ends[selected] - start < capacity) --start;
    first = std::min(start, std::max(first, ends[selected] - capacity));
}
int Panel::rowOf(int task) const {
    auto it = std::find(rows.begin(), rows.end(), task);
    return it == rows.end() ? -1 : int(it - rows.begin());
}
bool Panel::sameGroup(int a, int b) const {
    return a >= 0 && b >= 0 && a < count() && b < count() &&
           board().tasks[rows[a]].group() == board().tasks[rows[b]].group();
}
int Panel::spinnerWidth() const {
    return std::min(222, width - (narrow() ? 150 : 310));
}
// Slots run from the right edge inward, shared by drawing and hit testing.
Action Panel::button(int slot, int row) const {
    if (slot == 0) return Action::remove;
    if (showEdit && slot == 1) return Action::edit;
    if (slot == 1 + showEdit) return sameGroup(row, row + 1) ? Action::down : Action::none;
    return sameGroup(row, row - 1) ? Action::up : Action::none;
}
Hit Panel::hit(int x, int y) const {
    if (x < 0 || x >= width || y < 0 || y >= height())
        return {};
    if (y < top())
        return {!compact && x > width - 58 ? Action::more : Action::header};
    if (y >= bottom()) {
        if (!locked && x > width - 22 && y > height() - 22)
            return {Action::grip};
        if (x < (narrow() ? 60 : 145))
            return {Action::add};
        int dx = x - spinnerLeft();
        if (dx >= 0 && dx < spinnerWidth() && y >= bottom()+11 && y < bottom()+49) {
            if (dx < arrowWidth) return {Action::previous};
            if (dx >= spinnerWidth() - arrowWidth) return {Action::next};
            return {Action::workspace};
        }
        if (x >= width - 64)
            return {Action::restore};
        return {Action::header};
    }
    int offset = first + (y - top()) / line();
    if (offset >= first + shown())
        return {lines() ? Action::header : Action::add};
    for (auto &section : sections)
        if (section.offset == offset) return {Action::section, -1, section.group};
    int i = rowAt(offset);
    if (i < 0) return {};
    if (offset > std::max(first, taskStart(i))) return {Action::row, i};
    if (x < 60)
        return {Action::check, i};
    if (x >= width - 14 - 33 * buttons() && x < width - 14)
        return {button((width - 15 - x) / 33, i), i};
    return {Action::row, i};
}

namespace {
ARGB tint(DWORD rgb, BYTE alpha = 255) {
    return (DWORD(alpha) << 24) | rgb;
}
ARGB checkColor(DWORD rgb) {
    COLORREF color = Theme::colorRef(rgb);
    int brightness = 299 * GetRValue(color) + 587 * GetGValue(color) + 114 * GetBValue(color);
    return brightness >= 145000 ? 0xff153831 : 0xffffffff;
}
struct Canvas {
    Graphics g;
    FontFamily face{L"Microsoft YaHei UI"};
    Canvas(Bitmap &surface, float scale) : g(&surface) {
        g.Clear(Color(0u));
        g.ScaleTransform(scale, scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    }
    void box(float x, float y, float w, float h, float r, ARGB c, float stroke = 0) {
        GraphicsPath p;
        float d = r * 2;
        p.AddArc(x, y, d, d, 180, 90);
        p.AddArc(x + w - d, y, d, d, 270, 90);
        p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        p.AddArc(x, y + h - d, d, d, 90, 90);
        p.CloseFigure();
        if (stroke) {
            Pen pen(c, stroke);
            g.DrawPath(&pen, &p);
        } else {
            SolidBrush brush(c);
            g.FillPath(&brush, &p);
        }
    }
    void line(float x, float y, float u, float v, ARGB color, float width = 2) {
        Pen pen(color, width);
        pen.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
        g.DrawLine(&pen, x, y, u, v);
    }
    void text(const std::wstring &s, float x, float cy, float w, float size, ARGB c, bool bold = false,
              StringAlignment align = StringAlignmentNear, bool strike = false) {
        int style = (bold ? FontStyleBold : FontStyleRegular) | (strike ? FontStyleStrikeout : 0);
        Font f(&face, size, style, UnitPixel);
        Font fallback(L"Segoe UI", size, style, UnitPixel);
        SolidBrush brush(c);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetAlignment(align);
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        auto regular = f.GetLastStatus() == Ok ? &f : &fallback;
        // GDI+ does not link YaHei to an emoji font for supplementary symbols.
        // Split just those runs, keeping CJK glyphs and spaces in the panel font.
        auto emoji = [](wchar_t c) {
            return (c >= 0xd83c && c <= 0xd83e) || (c >= 0x2600 && c <= 0x27bf);
        };
        if (std::any_of(s.begin(), s.end(), emoji)) {
            Font symbols(L"Segoe UI Emoji", size, style, UnitPixel);
            if (symbols.GetLastStatus() == Ok) {
                struct Run { int start, count; Font *font; float width; };
                std::vector<Run> runs;
                float width = 0;
                fmt.SetAlignment(StringAlignmentNear);
                fmt.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
                for (size_t i = 0; i < s.size() && width < w;) {
                    size_t begin = i;
                    bool symbol = emoji(s[i]);
                    do {
                        if (IS_HIGH_SURROGATE(s[i]) && i + 1 < s.size() && IS_LOW_SURROGATE(s[i + 1])) ++i;
                        ++i;
                    } while (i < s.size() && (emoji(s[i]) == symbol || s[i] == 0xfe0f || s[i] == 0x200d));
                    auto font = symbol ? &symbols : regular;
                    RectF bounds;
                    g.MeasureString(s.data() + begin, int(i - begin), font, PointF(0, 0), &fmt, &bounds);
                    runs.push_back({int(begin), int(i - begin), font, bounds.Width});
                    width += bounds.Width;
                }
                float offset = std::max(0.f, w - width);
                if (align == StringAlignmentCenter) x += offset / 2;
                if (align == StringAlignmentFar) x += offset;
                for (auto &run : runs) {
                    g.DrawString(s.data() + run.start, run.count, run.font, RectF(x, cy - size, w, 2 * size), &fmt, &brush);
                    x += run.width;
                    w -= run.width;
                }
                return;
            }
        }
        g.DrawString(s.c_str(), -1, regular, RectF(x, cy - size, w, 2 * size), &fmt, &brush);
    }
    void check(float x, float y, float s, ARGB c) {
        line(x - 6 * s, y, x - 2 * s, y + 4 * s, c, 2.3f * s);
        line(x - 2 * s, y + 4 * s, x + 6 * s, y - 5 * s, c, 2.3f * s);
    }
    void logo(float x, float y, float size) {
        // Use board.svg coordinates so the mark scales with the panel's DPI.
        auto state = g.Save();
        g.TranslateTransform(x, y);
        g.ScaleTransform(size / 256, size / 256);
        box(8, 8, 240, 240, 68, 0xffffffff);
        SolidBrush pine(0xff094739), mint(0xff20cb9c);
        const Point top[] = {{48, 102}, {148, 102}, {128, 129}, {28, 129}};
        const Point bottom[] = {{75, 139}, {124, 139}, {104, 166}, {55, 166}};
        g.FillPolygon(&pine, top, 4);
        g.FillPolygon(&pine, bottom, 4);
        GraphicsPath slash;
        slash.AddLine(99, 187, 183, 75);
        slash.AddBezier(183, 75, 186, 71, 190, 69, 195, 69);
        slash.AddLine(228, 69, 144, 181);
        slash.AddBezier(144, 181, 141, 185, 137, 187, 132, 187);
        slash.CloseFigure();
        g.FillPath(&mint, &slash);
        g.Restore(state);
    }
    void icon(Action a, float x, float y, ARGB c) {
        Pen p(c, 1.8f);
        switch (a) {
        case Action::up:
        case Action::down: {
            float t = a == Action::up ? 1.f : -1.f;
            line(x - 5, y + 2 * t, x, y - 3 * t, c);
            line(x, y - 3 * t, x + 5, y + 2 * t, c);
            break;
        }
        case Action::edit:
            line(x - 4, y + 3, x + 3, y - 4, c, 4);
            line(x + 6, y - 7, x + 6.5f, y - 7.5f, c, 4);
            line(x - 7, y + 6, x - 6, y + 5, c, 2);
            break;
        case Action::remove:
            box(x - 5, y - 4, 10, 12, 2, c, 1.7f);
            line(x - 7, y - 5, x + 7, y - 5, c);
            line(x - 2, y - 8, x + 2, y - 8, c);
            line(x, y - 1, x, y + 4, c, 1.5f);
            break;
        case Action::more:
            for (int i = -1; i <= 1; ++i)
                box(x + 7.f * i - 2, y - 2, 4, 4, 2, c);
            break;
        case Action::restore:
            line(x - 8, y - 4, x + 2, y - 4, c);
            line(x - 8, y - 4, x - 3, y - 9, c);
            line(x - 8, y - 4, x - 3, y + 1, c);
            g.DrawArc(&p, x - 3, y - 4, 11.f, 11.f, -90.f, 180.f);
            line(x - 5, y + 7, x + 2, y + 7, c);
            break;
        default:
            break;
        }
    }
};
} // namespace

void drawThemeSample(const DRAWITEMSTRUCT &item, const Preferences &prefs) {
    const Theme &theme = prefs.theme;
    const float scale = GetDpiForWindow(item.hwndItem) / 96.f;
    int w = item.rcItem.right - item.rcItem.left, h = item.rcItem.bottom - item.rcItem.top;
    Bitmap surface(w, h, PixelFormat32bppPARGB);
    {
        Canvas c(surface, scale);
        float width = w / scale, height = h / scale;
        LinearGradientBrush wallpaper(PointF(0, 0), PointF(width, height), Color(0xff60748e), Color(0xffd7e5ee));
        c.g.FillRectangle(&wallpaper, 0.f, 0.f, width, height);
        c.box(0, 0, width, height, 10, tint(theme.background, BYTE(theme.opacity)));
        float cy = height / 2;
        c.logo(17, cy - 13, 26);
        c.text(prefs.tr(label::list), 56, cy, width - 150, float(theme.font), tint(theme.foreground), true);
        c.box(width - 82, cy - 2, 64, 4, 2, tint(theme.foreground, 0x32));
        c.box(width - 82, cy - 2, 40, 4, 2, tint(theme.accent));
    }
    Graphics(item.hDC).DrawImage(&surface, item.rcItem.left, item.rcItem.top, w, h);
}

namespace {
// Integer rectangles keep even a one-pixel strip crisp at fractional DPI scales.
void paintStrip(Graphics &g, const Theme &theme, RECT bounds, float scale) {
    int w = bounds.right - bounds.left, h = bounds.bottom - bounds.top;
    int grip = std::min(int(76 * scale), std::max(1, std::max(w, h) / 3));
    int gripW = w > h ? grip : w, gripH = h > w ? grip : h;
    SolidBrush background(tint(theme.background, 150)), accent(tint(theme.accent));
    g.FillRectangle(&background, bounds.left, bounds.top, w, h);
    g.FillRectangle(&accent, bounds.left + (w - gripW) / 2, bounds.top + (h - gripH) / 2, gripW, gripH);
}
} // namespace

void drawDockSample(const DRAWITEMSTRUCT &item, const Preferences &prefs, const DockRange &range) {
    int w = item.rcItem.right - item.rcItem.left, h = item.rcItem.bottom - item.rcItem.top;
    int dpi = int(GetDpiForWindow(item.hwndItem));
    float scale = dpi / 96.f;
    DockEdge edge = prefs.modes.edge == DockEdge::none ? DockEdge::right : prefs.modes.edge;
    auto band = [&](int depth) {
        return dockBand({0, 0}, {w, h}, edge, MulDiv(depth, dpi, 96), range.lengthPercent);
    };
    Bitmap sample(w, h, PixelFormat32bppPARGB);
    {
        Graphics g(&sample);
        g.Clear(Color(0xffe9eff6));
        SolidBrush paper(0xffffffff), line(0xffc9d5e3);
        g.FillRectangle(&paper, w / 6, h / 4, 2 * w / 3, h / 2);
        for (int i = 0; i < 3; ++i)
            g.FillRectangle(&line, w / 4, h * (7 + i * 3) / 20, i == 2 ? w / 3 : w / 2, h / 28);

        RECT zone = band(range.depth);
        Rect highlight(zone.left, zone.top, zone.right - zone.left, zone.bottom - zone.top);
        SolidBrush blue(0x99509eff);
        // When the strip covers the entire hover area, overlay the blue tint.
        if (range.depth > range.strip) g.FillRectangle(&blue, highlight);
        paintStrip(g, prefs.theme, band(range.strip), scale);
        if (range.depth <= range.strip) g.FillRectangle(&blue, highlight);

        // Point toward the docked edge, keeping the cursor inside the preview.
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform((zone.left + zone.right) / 2.f, (zone.top + zone.bottom) / 2.f);
        g.ScaleTransform(edge == DockEdge::right ? -scale : scale, edge == DockEdge::bottom ? -scale : scale);
        PointF cursor[] = {{0, 0}, {0, 17}, {4, 13}, {8, 21}, {12, 19}, {8, 11}, {15, 11}};
        Pen outline(0xff20334c, 1.5f);
        outline.SetLineJoin(LineJoinRound);
        g.FillPolygon(&paper, cursor, int(std::size(cursor)));
        g.DrawPolygon(&outline, cursor, int(std::size(cursor)));
    }
    Graphics(item.hDC).DrawImage(&sample, item.rcItem.left, item.rcItem.top, w, h);
}

void Panel::paintEdge(void *pixels, int w, int h, float scale) const {
    Bitmap surface(w, h, w * 4, PixelFormat32bppPARGB, static_cast<BYTE *>(pixels));
    Graphics g(&surface);
    g.Clear(Color(0u));
    paintStrip(g, theme, {0, 0, w, h}, scale);
}

void Panel::paint(void *pixels, int w, int h, float scale) const {
    const auto &current = board();
    Bitmap surface(w, h, w * 4, PixelFormat32bppPARGB, static_cast<BYTE *>(pixels));
    Canvas c(surface, scale);
    const float W = float(width), H = float(height()), foot = float(bottom());
    const auto ink = tint(theme.foreground), accent = tint(theme.accent);
    const auto muted = tint(theme.foreground, 190), dim = tint(theme.foreground, 90);
    const auto check = checkColor(theme.accent);
    const int font = theme.font;
    c.box(0, 0, W - 1, H - 1, 18, tint(theme.background, BYTE(theme.opacity)));
    c.box(1, 1, W - 3, H - 3, 17, tint(theme.foreground, 0x36), 1);
    if (!compact) {
        c.logo(21, 17, 28);
        c.text(tr(label::list), 61, 31, 145, 21, ink, true);
        int done = int(std::count_if(current.tasks.begin(), current.tasks.end(), [](auto &t) { return t.done; }));
        int total = int(current.tasks.size());
        std::wstring counter = std::to_wstring(done) + L" / " + std::to_wstring(total);
        c.text(counter, W - 155, 31, 85, 15, muted, true, StringAlignmentFar);
        if (W >= 490 && total) {
            c.box(W - 235, 29, 96, 4, 2, tint(theme.foreground, 0x32));
            if (done)
                c.box(W - 235, 29, std::max(4.f, 96.f * done / total), 4, 2, accent);
        }
        if (hot.action == Action::more)
            c.box(W - 52, 14, 36, 34, 9, tint(theme.foreground, 0x24));
        c.icon(Action::more, W - 34, 31, ink);
        c.line(22, 57, W - 22, 57, tint(theme.foreground, 0x29), 1);
    }
    if (!lines()) {
        c.text(tr(label::empty), 0, top() + 41.f, W, 20, ink, true,
               StringAlignmentCenter);
        c.text(tr(label::addHint), 0, top() + 76.f, W, 15, accent, false, StringAlignmentCenter);
    }
    for (const auto &section : sections) {
        if (section.offset < first || section.offset >= first + shown()) continue;
        auto group = section.group;
        float y = top() + (section.offset - first + .5f) * line();
        constexpr label::Text titles[] = {label::pinned, label::inProgress, label::unplanned, label::completed};
        bool hover = hot == Hit{Action::section, -1, group};
        auto color = hover || group == Group::inProgress || group == Group::pinned ? accent : muted;
        if (hover)
            c.box(11, y - line()/2.f + 1, W - 22, line() - 2.f, 9, tint(theme.foreground, 0x19));
        if (folded(group)) {
            c.line(32, y - 5, 37, y, color);
            c.line(37, y, 32, y + 5, color);
        } else c.icon(Action::down, 35, y, color);
        c.text(tr(titles[int(group)]), 54, y, 100, 15, color, true);
        c.line(160, y, W - 76, y, tint(theme.foreground, 40), 1);
        c.text(std::to_wstring(section.count), W - 74, y, 51, 14, color, true, StringAlignmentFar);
    }
    int begin = int(std::upper_bound(ends.begin(), ends.end(), first) - ends.begin());
    for (int i = begin; i < count() && starts[i] < first + shown(); ++i) {
        const auto &t = current.tasks[rows[i]];
        int taskLine = taskStart(i);
        int start = std::max(first, taskLine);
        int end = std::min(first + shown(), ends[i]);
        if (start >= end) continue;
        float cy = float(top() + (start - first) * line() + line() / 2);
        bool active = hot.index == i || selected == i;
        if (active)
            c.box(11, cy - line() / 2.f + 1, W - 22, (end-start)*line() - 2.f, 9,
                  selected == i ? tint(theme.accent, 0x24) : tint(theme.foreground, 0x19));
        float r = std::clamp(font * .41f, 8.f, 13.f);
        bool over = hot == Hit{Action::check, i};
        if (t.done) {
            c.box(35 - r, cy - r, 2 * r, 2 * r, 5, over ? accent : tint(theme.accent, 185));
            c.check(35, cy, r / 11, check);
        } else
            c.box(35 - r, cy - r, 2 * r, 2 * r, 5,
                  over ? accent : tint(theme.foreground, t.group() == Group::unplanned ? 134 : 220), 2.1f);
        size_t pos = 0;
        for (int n = taskLine; n < end; ++n) {
            auto stop = t.text.find(L'\n', pos);
            if (n >= start) {
                auto part = t.text.substr(pos, stop - pos);
                if (!part.empty() && part.back() == L'\r') part.pop_back();
                c.text(part, 62, cy + (n-start)*line(), W - (active && n==start ? 83 + 33 * buttons() : 88),
                       float(font), t.done ? tint(theme.foreground, 124) :
                                    t.group() == Group::unplanned ? tint(theme.foreground, 158) : ink,
                       true, StringAlignmentNear, t.done);
            }
            pos = stop + 1;
        }
        if (active) {
            for (int k = 0; k < buttons(); ++k) {
                auto a = button(k, i);
                if (a == Action::none)
                    continue;
                float x = W - 31 - 33.f * k;
                bool hover = hot == Hit{a, i};
                if (hover)
                    c.box(x - 15, cy - 15, 30, 30, 7, tint(theme.foreground, 0x25));
                c.icon(a, x, cy, hover ? (a == Action::remove ? 0xffff8c8c : accent) : muted);
            }
        }
        if (target == i && i != dragging && sameGroup(dragging, i)) {
            float y = cy - line()/2.f + (i > dragging ? (end-start)*line() : 0);
            c.line(20, y, W - 20, y, accent);
        }
    }
    if (shown() < lines()) {
        float span = float(shown() * line()), bar = std::max(16.f, span * shown() / lines());
        c.box(W - 7, top() + (span - bar) * first / (lines() - shown()), 3, bar, 1.5f, tint(theme.foreground, 0x68));
    }
    c.line(22, foot, W - 22, foot, tint(theme.foreground, 0x29), 1);
    float y = foot + 30;
    if (hot.action == Action::add)
        c.box(13, y - 19, narrow() ? 44.f : 130.f, 38, 10, tint(theme.accent, 0x21));
    c.line(27, y, 43, y, accent, 2.5f);
    c.line(35, y - 8, 35, y + 8, accent, 2.5f);
    if (!narrow()) c.text(tr(label::add), 58, y, 86, 17, accent, true);
    if (spinnerLeft() > 220) {
        c.box(145, y - 11, 62, 22, 5, tint(theme.foreground, 0x49), 1);
        c.text(L"Ctrl + N", 145, y, 62, 13, muted, false, StringAlignmentCenter);
    }
    float left = float(spinnerLeft()), right = left + spinnerWidth();
    c.box(left, y - 19, right - left, 38, 10, tint(theme.foreground, 18));
    c.box(left, y - 19, right - left, 38, 10, tint(theme.foreground, 48), 1);
    for (auto action : {Action::previous, Action::next}) {
        float sign = action == Action::previous ? -1.f : 1.f;
        float x = (sign < 0 ? left : right) - sign * arrowWidth / 2;
        auto color = spaces.size() == 1 ? dim : hot.action == action ? accent : muted;
        c.line(x - 2 * sign, y - 5, x + 3 * sign, y, color);
        c.line(x - 2 * sign, y + 5, x + 3 * sign, y, color);
    }
    auto nameColor = hot.action == Action::workspace ? accent : ink;
    c.text(current.name, left + arrowWidth, y, right - left - 2 * arrowWidth - 17, 15, nameColor, true,
           StringAlignmentCenter);
    c.icon(Action::down, right - arrowWidth - 9, y, nameColor);
    c.icon(Action::restore, W - 35, y,
           current.trash.empty() ? dim : (hot.action == Action::restore ? accent : muted));
    if (!locked)
        for (float d : {8.f, 13.f})
            c.line(W - 10 - d, H - 10, W - 10, H - 10 - d, tint(theme.foreground, 0x55), 1.3f);
}
