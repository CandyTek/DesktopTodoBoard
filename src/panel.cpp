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
    return int(std::upper_bound(offsets.begin(), offsets.end(), offset) - offsets.begin()) - 1;
}
int Panel::bottom() const {
    return top() + (count() ? shown() * line() : 112) + 8;
}
void Panel::sync() {
    rows = board.visible(hideDone);
    if (raise && !hideDone)
        std::stable_partition(rows.begin(), rows.end(), [&](int i) { return board.tasks[i].done; });
    offsets.assign(1, 0);
    for (int id : rows) {
        const auto &s = board.tasks[id].text;
        offsets.push_back(lines() + 1 + int(std::count(s.begin(), s.end(), L'\n')));
    }
    first = std::clamp(first, 0, lines() - shown());
    selected = std::clamp(selected, -1, count() - 1);
    hot = {};
}
void Panel::reveal(int i) {
    selected = std::clamp(i, 0, std::max(count() - 1, 0));
    if (!count()) {
        selected = -1;
        return;
    }
    first = std::min(offsets[selected], std::max(first, offsets[selected + 1] - capacity));
}
int Panel::rowOf(int task) const {
    auto it = std::find(rows.begin(), rows.end(), task);
    return it == rows.end() ? -1 : int(it - rows.begin());
}
bool Panel::sameGroup(int a, int b) const {
    return a >= 0 && b >= 0 && a < count() && b < count() &&
           (!raise || board.tasks[rows[a]].done == board.tasks[rows[b]].done);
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
        if (x < 163)
            return {Action::add};
        if (x >= width - 64)
            return {Action::restore};
        if (x >= width - 190)
            return {Action::filter};
        return {Action::header};
    }
    int offset = first + (y - top()) / line();
    if (offset >= first + shown())
        return {count() ? Action::header : Action::add};
    int i = rowAt(offset);
    if (offset > std::max(first, offsets[i])) return {Action::row, i};
    if (x < 60)
        return {Action::check, i};
    if (x >= width - 14 - 33 * buttons() && x < width - 14)
        return {button((width - 15 - x) / 33, i), i};
    return {Action::row, i};
}

namespace {
constexpr ARGB mint = 0xff77e6c3, ink = 0xfffafbff, muted = 0xffb5bfc9, dim = 0x929faab5;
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
              StringAlignment align = StringAlignmentNear) {
        Font f(&face, size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
        Font fallback(L"Segoe UI", size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
        SolidBrush brush(c);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetAlignment(align);
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        g.DrawString(s.c_str(), -1, f.GetLastStatus() == Ok ? &f : &fallback,
                     RectF(x, cy - size, w, 2 * size), &fmt, &brush);
    }
    void check(float x, float y, float s, ARGB c) {
        line(x - 6 * s, y, x - 2 * s, y + 4 * s, c, 2.3f * s);
        line(x - 2 * s, y + 4 * s, x + 6 * s, y - 5 * s, c, 2.3f * s);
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
        case Action::filter:
            g.DrawBezier(&p, x - 9, y, x - 4, y - 8, x + 4, y - 8, x + 9, y);
            g.DrawBezier(&p, x - 9, y, x - 4, y + 8, x + 4, y + 8, x + 9, y);
            g.DrawEllipse(&p, x - 2, y - 2, 4.f, 4.f);
            break;
        default:
            break;
        }
    }
};
} // namespace

void Panel::paint(void *pixels, int w, int h, float scale) const {
    Bitmap surface(w, h, w * 4, PixelFormat32bppPARGB, static_cast<BYTE *>(pixels));
    Canvas c(surface, scale);
    const float W = float(width), H = float(height()), foot = float(bottom());
    c.box(0, 0, W - 1, H - 1, 18, Color(BYTE(opacity), 12, 16, 24).GetValue());
    c.box(1, 1, W - 3, H - 3, 17, 0x36ffffff, 1);
    if (!compact) {
        c.box(22, 18, 26, 26, 8, mint);
        c.check(35, 31, 1.12f, 0xff153d39);
        c.text(L"待办清单", 61, 31, 145, 21, ink, true);
        int done = int(std::count_if(board.tasks.begin(), board.tasks.end(), [](auto &t) { return t.done; }));
        int total = int(board.tasks.size());
        std::wstring counter = std::to_wstring(done) + L" / " + std::to_wstring(total);
        c.text(counter, W - 155, 31, 85, 15, muted, true, StringAlignmentFar);
        if (W >= 490 && total) {
            c.box(W - 235, 29, 96, 4, 2, 0x32ffffff);
            if (done)
                c.box(W - 235, 29, std::max(4.f, 96.f * done / total), 4, 2, mint);
        }
        if (hot.action == Action::more)
            c.box(W - 52, 14, 36, 34, 9, 0x24ffffff);
        c.icon(Action::more, W - 34, 31, ink);
        c.line(22, 57, W - 22, 57, 0x29ffffff, 1);
    }
    if (!count()) {
        c.text(board.tasks.empty() ? L"还没有待办" : L"待办已全部完成", 0, top() + 41.f, W, 20, ink, true,
               StringAlignmentCenter);
        c.text(L"点击这里添加一项", 0, top() + 76.f, W, 15, mint, false, StringAlignmentCenter);
    }
    for (int i = rowAt(first); i < count() && offsets[i] < first + shown(); ++i) {
        const auto &t = board.tasks[rows[i]];
        int start = std::max(first, offsets[i]);
        int end = std::min(first + shown(), offsets[i+1]);
        float cy = float(top() + (start - first) * line() + line() / 2);
        bool active = hot.index == i || selected == i;
        if (active)
            c.box(11, cy - line() / 2.f + 1, W - 22, (end-start)*line() - 2.f, 9,
                  selected == i ? 0x2477e6c3 : 0x19ffffff);
        float r = std::clamp(font * .41f, 8.f, 13.f);
        bool over = hot == Hit{Action::check, i};
        if (t.done) {
            c.box(35 - r, cy - r, 2 * r, 2 * r, 5, over ? mint : 0xa57dd6bd);
            c.check(35, cy, r / 11, 0xff153831);
        } else
            c.box(35 - r, cy - r, 2 * r, 2 * r, 5, over ? mint : 0xdfedf3f8, 2.1f);
        size_t pos = 0;
        for (int n = offsets[i]; n < end; ++n) {
            auto stop = t.text.find(L'\n', pos);
            if (n >= start) {
                auto part = t.text.substr(pos, stop - pos);
                if (!part.empty() && part.back() == L'\r') part.pop_back();
                c.text(part, 62, cy + (n-start)*line(), W - (active && n==start ? 83 + 33 * buttons() : 88),
                       float(font), t.done ? 0x90c9d1db : ink, true);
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
                    c.box(x - 15, cy - 15, 30, 30, 7, 0x25ffffff);
                c.icon(a, x, cy, hover ? (a == Action::remove ? 0xffff8c8c : mint) : muted);
            }
        }
        if (target == i && i != dragging && sameGroup(dragging, i)) {
            float y = cy - line()/2.f + (i > dragging ? (end-start)*line() : 0);
            c.line(20, y, W - 20, y, mint);
        }
    }
    if (shown() < lines()) {
        float span = float(shown() * line()), bar = std::max(16.f, span * shown() / lines());
        c.box(W - 7, top() + (span - bar) * first / (lines() - shown()), 3, bar, 1.5f, 0x68ffffff);
    }
    c.line(22, foot, W - 22, foot, 0x29ffffff, 1);
    float y = foot + 30;
    if (hot.action == Action::add)
        c.box(13, y - 19, 141, 38, 10, 0x2177e6c3);
    c.line(27, y, 43, y, mint, 2.5f);
    c.line(35, y - 8, 35, y + 8, mint, 2.5f);
    c.text(L"添加待办", 58, y, 98, 17, mint, true);
    if (W > 485) {
        c.box(145, y - 11, 62, 22, 5, 0x49ffffff, 1);
        c.text(L"Ctrl + N", 145, y, 62, 13, muted, false, StringAlignmentCenter);
    }
    ARGB fc = hideDone || hot.action == Action::filter ? mint : muted;
    c.icon(Action::filter, W - 169, y, fc);
    if (hideDone)
        c.line(W - 177, y + 8, W - 161, y - 8, mint);
    c.text(hideDone ? L"显示已完成" : L"隐藏已完成", W - 150, y, 90, 15, fc);
    c.line(W - 61, y - 8, W - 61, y + 8, 0x42ffffff, 1);
    c.icon(Action::restore, W - 35, y,
           board.trash.empty() ? dim : (hot.action == Action::restore ? mint : muted));
    if (!locked)
        for (float d : {8.f, 13.f})
            c.line(W - 10 - d, H - 10, W - 10, H - 10 - d, 0x55ffffff, 1.3f);
}
