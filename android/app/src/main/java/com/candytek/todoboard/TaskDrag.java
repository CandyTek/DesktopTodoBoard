package com.candytek.todoboard;

import android.content.ClipData;
import android.graphics.drawable.ColorDrawable;
import android.view.DragEvent;
import android.view.View;
import android.widget.ListView;

/** A local drag never places task text on the clipboard or exposes it to another app. */
final class TaskDrag implements View.OnDragListener, Runnable {
    private final ListView list;
    private final Repository repo;
    private final ColorDrawable marker;
    private final int inset, step;
    private String source, anchor;
    private int y;
    private boolean after, scrolling;

    TaskDrag(ListView list, Repository repo) {
        this.list = list;
        this.repo = repo;
        marker = new ColorDrawable(list.getContext().getColor(R.color.accent));
        inset = Ui.dp(list.getContext(), 21);
        step = Ui.dp(list.getContext(), 6);
        list.setOnDragListener(this);
    }

    static boolean start(View view, Board.Row row) {
        return view.startDragAndDrop(ClipData.newPlainText("", ""), new View.DragShadowBuilder(view), row, 0);
    }

    @Override public boolean onDrag(View view, DragEvent event) {
        switch (event.getAction()) {
            case DragEvent.ACTION_DRAG_STARTED:
                if (!(event.getLocalState() instanceof Board.Row)) return false;
                source = ((Board.Row) event.getLocalState()).id;
                return true;
            case DragEvent.ACTION_DRAG_LOCATION:
                y = Math.round(event.getY());
                mark();
                if (!scrolling && direction() != 0) {
                    scrolling = true;
                    list.postOnAnimation(this);
                }
                return true;
            case DragEvent.ACTION_DROP:
                y = Math.round(event.getY());
                mark();
                clear();
                return anchor != null && repo.change(board -> board.place(source, anchor, after));
            case DragEvent.ACTION_DRAG_EXITED:
            case DragEvent.ACTION_DRAG_ENDED:
                clear();
                return true;
            default: return true;
        }
    }

    private void clear() {
        list.removeCallbacks(this);
        scrolling = false;
        list.getOverlay().remove(marker);
    }

    private void mark() {
        list.getOverlay().remove(marker);
        anchor = null;
        int index = list.pointToPosition(list.getWidth() / 2, y);
        if (index == ListView.INVALID_POSITION || index >= list.getCount()) return;
        Object item = list.getItemAtPosition(index);
        if (!(item instanceof Board.Row)) return;
        Board.Row row = (Board.Row) item;
        Board.Row moving = repo.board().task(source);
        if (moving == null || moving.has(Board.TRASH) || row.id.equals(source)
                || row.group() != moving.group() || !row.parent.equals(moving.parent)) return;
        View over = list.getChildAt(index - list.getFirstVisiblePosition());
        if (over == null) return;
        anchor = row.id;
        after = y > (over.getTop() + over.getBottom()) / 2;
        int edge = after ? over.getBottom() : over.getTop();
        int half = Math.max(1, step / 4);
        marker.setBounds(inset, edge - half, list.getWidth() - inset, edge + half);
        list.getOverlay().add(marker);
    }

    private int direction() {
        return y < 2 * inset ? -1 : y > list.getHeight() - 2 * inset ? 1 : 0;
    }

    @Override public void run() {
        int direction = direction();
        scrolling = direction != 0 && list.canScrollList(direction) && list.isAttachedToWindow();
        if (scrolling) {
            list.scrollListBy(direction * step);
            mark();
            list.postOnAnimation(this);
        }
    }
}
