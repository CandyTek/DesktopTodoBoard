#pragma once
#include <windows.h>

enum class DockEdge { none, left, top, right, bottom };

struct DockRange {
    static constexpr int minDepth = 1, maxDepth = 64;
    static constexpr int minLength = 10, maxLength = 100;
    static constexpr int minStrip = 1, maxStrip = 5;
    int depth = 8, lengthPercent = 100, strip = 2; // Depth and strip are in logical pixels.
};

DockEdge nearestEdge(RECT work, POINT pos, SIZE size, int threshold);
POINT fitPanel(RECT work, POINT pos, SIZE size, DockEdge edge);
RECT dockBand(POINT pos, SIZE size, DockEdge edge, int depth, int lengthPercent);

// The saved position always describes the fully open panel. Only the portion
// inside its own work area is sent to the compositor, even between monitors.
struct DockFrame {
    POINT pos, source;
    SIZE size;
};

struct DockSlide {
    static constexpr int duration = 144;
    static constexpr int hideDelay = 420, showDelay = 80;
    bool folded() const { return elapsed == duration; }
    bool moving() const { return elapsed != (hiding ? duration : 0); }
    bool open() const { return !elapsed && !hiding; }
    void pause() { deadline = lastFrame = 0; }
    bool tick(ULONGLONG now, bool inside);
    DockFrame frame(POINT pos, SIZE size, DockEdge edge, int strip, int lengthPercent) const;

private:
    ULONGLONG deadline = 0, lastFrame = 0;
    int elapsed = 0;
    bool hiding = false;
};
