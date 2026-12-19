#include "docking.h"
#include <algorithm>
#include <cmath>

DockEdge nearestEdge(RECT work, POINT pos, SIZE size, int threshold) {
    DockEdge edge = DockEdge::none;
    int best = threshold + 1;
    // Leave room to undock a nearly full-height or full-width panel. When it
    // spans an entire axis, only an intentional drag past that edge counts.
    auto consider = [&](DockEdge candidate, int gap, int room) {
        if (gap < best && gap <= (room > 1 ? room / 3 : -1)) {
            edge = candidate;
            best = gap;
        }
    };
    int roomX = work.right - work.left - size.cx, roomY = work.bottom - work.top - size.cy;
    consider(DockEdge::left, pos.x - work.left, roomX);
    consider(DockEdge::top, pos.y - work.top, roomY);
    consider(DockEdge::right, work.right - pos.x - size.cx, roomX);
    consider(DockEdge::bottom, work.bottom - pos.y - size.cy, roomY);
    return edge;
}

POINT fitPanel(RECT work, POINT pos, SIZE size, DockEdge edge) {
    LONG right = std::max(work.left, work.right - size.cx);
    LONG bottom = std::max(work.top, work.bottom - size.cy);
    pos.x = std::clamp(pos.x, work.left, right);
    pos.y = std::clamp(pos.y, work.top, bottom);
    if (edge == DockEdge::left) pos.x = work.left;
    if (edge == DockEdge::top) pos.y = work.top;
    if (edge == DockEdge::right) pos.x = right;
    if (edge == DockEdge::bottom) pos.y = bottom;
    return pos;
}

// Both the hover area and the visible strip start at the work-area edge.
// Center them on the same segment of the expanded panel, with independent depths.
RECT dockBand(POINT pos, SIZE size, DockEdge edge, int depth, int lengthPercent) {
    if (edge == DockEdge::none || size.cx <= 0 || size.cy <= 0) return {};
    bool vertical = edge == DockEdge::left || edge == DockEdge::right;
    int along = vertical ? size.cy : size.cx;
    int length = std::clamp(MulDiv(along, lengthPercent, 100), 1, along);
    int inset = (along - length) / 2;
    depth = std::clamp<int>(depth, 1, vertical ? size.cx : size.cy);
    if (vertical) {
        pos.y += inset;
        if (edge == DockEdge::right) pos.x += size.cx - depth;
        return {pos.x, pos.y, pos.x + depth, pos.y + length};
    }
    pos.x += inset;
    if (edge == DockEdge::bottom) pos.y += size.cy - depth;
    return {pos.x, pos.y, pos.x + length, pos.y + depth};
}

bool DockSlide::tick(ULONGLONG now, bool inside) {
    bool shouldHide = !inside;
    if (shouldHide != hiding) {
        if (!deadline) deadline = now + (inside ? showDelay : hideDelay);
        if (now >= deadline) {
            hiding = shouldHide;
            deadline = 0;
            lastFrame = now;
        }
    } else deadline = 0;
    if (!moving()) return false;
    int step = lastFrame ? int(std::min<ULONGLONG>(now - lastFrame, duration)) : 0;
    elapsed = std::clamp(elapsed + (hiding ? step : -step), 0, duration);
    lastFrame = now;
    return true;
}

DockFrame DockSlide::frame(POINT pos, SIZE size, DockEdge edge, int strip, int lengthPercent) const {
    DockFrame result{pos, {}, size};
    if (!elapsed || edge == DockEdge::none) return result;
    if (folded()) {
        RECT bar = dockBand(pos, size, edge, strip, lengthPercent);
        return {{bar.left, bar.top}, {}, {bar.right - bar.left, bar.bottom - bar.top}};
    }
    bool horizontal = edge == DockEdge::left || edge == DockEdge::right;
    LONG &extent = horizontal ? result.size.cx : result.size.cy;
    double t = double(elapsed) / duration;
    int cut = int(std::round(std::max<LONG>(0, extent - strip) * t * t * (3 - 2 * t)));
    extent -= cut;
    switch (edge) {
    case DockEdge::left:   result.source.x = cut; break;
    case DockEdge::top:    result.source.y = cut; break;
    case DockEdge::right:  result.pos.x += cut; break;
    case DockEdge::bottom: result.pos.y += cut; break;
    default: break;
    }
    return result;
}
