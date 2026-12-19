#pragma once
#include "store.h"
#include "preferences.h"

void drawThemeSample(const DRAWITEMSTRUCT &item, const Preferences &prefs);
void drawDockSample(const DRAWITEMSTRUCT &item, const Preferences &prefs, const DockRange &range);

enum class Action { none, header, more, add, filter, restore, grip, row, check, up, down, edit, remove,
                    section, pin, planning, previous, workspace, next };
struct Hit {
    Action action = Action::none;
    int index = -1; // index into visible rows
    Group group = Group::inProgress;
    bool operator==(Hit other) const { return action == other.action && index == other.index && group == other.group; }
};
struct Section {
    Group group;
    int offset, count;
};
struct Panel : Preferences {
    Workspaces spaces;
    Board &board() { return spaces.current(); }
    const Board &board() const { return spaces.current(); }
    std::vector<int> rows;
    std::vector<Section> sections;
    std::vector<int> starts, ends; // task line ranges, excluding section headers
    int totalLines = 0;
    int lines() const { return totalLines; }
    int rowAt(int offset) const;
    int taskStart(int i) const { return starts[i]; }
    int rowY(int i) const { return top() + (taskStart(i) - first) * line(); }
    int first = 0, selected = -1, dragging = -1, target = -1;
    Hit hot;
    int width = 1000, capacity = 24;
    bool locked = false, compact = false;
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
    bool narrow() const { return width < 520; }
    int spinnerWidth() const;
    int spinnerLeft() const { return (width - spinnerWidth()) / 2; }
    static constexpr int arrowWidth = 32;
    void sync();
    void toggleSection(Group group);
    void reveal(int i);
    Hit hit(int x, int y) const;
    void paint(void *pixels, int w, int h, float scale) const;
    void paintEdge(void *pixels, int w, int h, float scale) const;
};
