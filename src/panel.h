#pragma once
#include "store.h"
#include "preferences.h"

void drawThemeSample(const DRAWITEMSTRUCT &item, const Preferences &prefs);

enum class Action { none, header, more, add, filter, restore, grip, row, check, up, down, edit, remove };
struct Hit {
    Action action = Action::none;
    int index = -1; // index into visible rows
    bool operator==(Hit other) const { return action == other.action && index == other.index; }
};
struct Panel : Preferences {
    Board board;
    std::vector<int> rows;
    std::vector<int> offsets{0}; // cumulative display lines, including an end sentinel
    int lines() const { return offsets.back(); }
    int rowAt(int offset) const;
    int rowY(int i) const { return top() + (offsets[i] - first) * line(); }
    int first = 0, selected = -1, dragging = -1, target = -1;
    Hit hot;
    int width = 1000, capacity = 24;
    bool hideDone = false, raise = true, locked = false, compact = false;
    bool showArrows = false, showEdit = false, confirmDelete = true;
    int buttons() const { return 1 + showEdit + 2 * showArrows; }
    Action button(int slot, int row) const;
    bool sameGroup(int a, int b) const;
    int rowOf(int task) const;
    int top() const { return compact ? 12 : 66; }
    int line() const { return theme.font + 15; }
    int count() const { return int(rows.size()); }
    int shown() const;
    int bottom() const;
    int height() const { return bottom() + 63; }
    void sync();
    void reveal(int i);
    Hit hit(int x, int y) const;
    void paint(void *pixels, int w, int h, float scale) const;
};
