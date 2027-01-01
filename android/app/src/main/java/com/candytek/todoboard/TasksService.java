package com.candytek.todoboard;

import android.content.Intent;
import android.graphics.Paint;
import android.view.View;
import android.widget.RemoteViews;
import android.widget.RemoteViewsService;

import java.util.ArrayList;
import java.util.List;

/** A separate adapter per (widget, workspace). Only the row action is mutable. */
public final class TasksService extends RemoteViewsService {
    @Override public RemoteViewsFactory onGetViewFactory(Intent intent) {
        return new Factory(intent.getStringExtra("space"), intent.getIntExtra("widget", -1));
    }

    private final class Factory implements RemoteViewsFactory {
        private final String space;
        private final int widgetId;
        private List<Board.Row> rows = new ArrayList<>();
        Factory(String space, int widgetId) { this.space = space; this.widgetId = widgetId; }
        @Override public void onCreate() { onDataSetChanged(); }
        @Override public void onDestroy() { rows.clear(); }
        @Override public void onDataSetChanged() {
            Repository repo = Repository.get(TasksService.this);
            rows = repo.board().tasks(space);
            if (repo.prefs.getBoolean("feature" + widgetId, false)) rows.removeIf(r -> r.has(Board.DONE));
        }
        @Override public int getCount() { return rows.size(); }
        @Override public long getItemId(int index) {
            return index < rows.size() ? Long.parseLong(rows.get(index).id.substring(0, 15), 16) : index;
        }
        @Override public boolean hasStableIds() { return true; }
        @Override public int getViewTypeCount() { return 1; }
        @Override public RemoteViews getLoadingView() { return null; }

        @Override public RemoteViews getViewAt(int index) {
            if (index < 0 || index >= rows.size()) return null;
            Board.Row task = rows.get(index);
            boolean done = task.has(Board.DONE);
            RemoteViews item = new RemoteViews(getPackageName(), R.layout.widget_task);
            item.setTextViewText(R.id.w_text, task.text);
            item.setTextColor(R.id.w_text, done ? 0xFF9CBEB1 : 0xFFFFFFFF);
            item.setInt(R.id.w_text, "setPaintFlags", Paint.ANTI_ALIAS_FLAG | (done ? Paint.STRIKE_THRU_TEXT_FLAG : 0));
            item.setImageViewResource(R.id.w_check, done ? R.drawable.ic_done : R.drawable.ic_circle);
            item.setViewVisibility(R.id.w_pin, !done && task.has(Board.PIN) ? View.VISIBLE : View.GONE);
            item.setOnClickFillInIntent(R.id.w_row, new Intent().putExtra("task", task.id).putExtra("checked", !done));
            return item;
        }
    }
}
