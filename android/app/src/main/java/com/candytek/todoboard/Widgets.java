package com.candytek.todoboard;

import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
import android.appwidget.AppWidgetProvider;
import android.content.BroadcastReceiver;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.widget.RemoteViews;
import android.widget.Toast;

import java.util.List;

import static com.candytek.todoboard.Board.Row;

public final class Widgets {
    enum Kind {
        LIST(ListWidget.class, R.layout.widget_list, R.string.widget_list, R.string.widget_list_detail, 208),
        FOCUS(FocusWidget.class, R.layout.widget_focus, R.string.widget_focus, R.string.widget_focus_detail, 144),
        PROGRESS(ProgressWidget.class, R.layout.widget_progress, R.string.widget_progress, R.string.widget_progress_detail, 156),
        CAPTURE(CaptureWidget.class, R.layout.widget_capture, R.string.widget_capture, R.string.widget_capture_detail, 62);

        final Class<? extends Provider> provider;
        final int layout, label, detail, height;
        Kind(Class<? extends Provider> provider, int layout, int label, int detail, int height) {
            this.provider = provider;
            this.layout = layout;
            this.label = label;
            this.detail = detail;
            this.height = height;
        }
    }

    public static final class ListWidget extends Provider { public ListWidget() { super(Kind.LIST); } }
    public static final class FocusWidget extends Provider { public FocusWidget() { super(Kind.FOCUS); } }
    public static final class ProgressWidget extends Provider { public ProgressWidget() { super(Kind.PROGRESS); } }
    public static final class CaptureWidget extends Provider { public CaptureWidget() { super(Kind.CAPTURE); } }

    public abstract static class Provider extends AppWidgetProvider {
        private final Kind kind;
        Provider(Kind kind) { this.kind = kind; }
        @Override public void onUpdate(Context context, AppWidgetManager manager, int[] ids) {
            for (int id : ids) update(context, manager, kind, id);
        }
        @Override public void onAppWidgetOptionsChanged(Context c, AppWidgetManager mgr, int id, Bundle options) {
            update(c, mgr, kind, id);
        }
        @Override public void onDeleted(Context c, int[] ids) {
            for (int id : ids) Repository.get(c).prefs.edit().remove("space" + id).remove("focus" + id)
                    .remove("glass" + id).remove("feature" + id).apply();
        }
    }

    static void refresh(Context c) {
        AppWidgetManager manager = AppWidgetManager.getInstance(c);
        for (Kind kind : Kind.values()) {
            int[] ids = manager.getAppWidgetIds(new ComponentName(c, kind.provider));
            for (int id : ids) update(c, manager, kind, id);
        }
    }

    static String space(Repository repo, int id) {
        String saved = repo.prefs.getString("space" + id, "");
        return repo.board().isSpace(saved) ? saved : repo.active();
    }

    private static void update(Context c, AppWidgetManager manager, Kind kind, int id) {
        Repository repo = Repository.get(c);
        String space = space(repo, id);
        RemoteViews views = build(c, kind, id, repo.board(), space, false);
        manager.updateAppWidget(id, views);
        if (kind == Kind.LIST) manager.notifyAppWidgetViewDataChanged(id, R.id.w_tasks);
    }

    private static Intent command(Context c, Class<?> target, String action, int id, String space) {
        return new Intent(c, target).setAction(action).putExtra("widget", id).putExtra("space", space)
                .setData(new Uri.Builder().scheme("todoboard").authority("widget")
                        .appendPath(Integer.toString(id)).appendPath(action).appendPath(space).build());
    }

    private static PendingIntent activity(Context c, int id, String space, String task, int flags, boolean open) {
        String action = open ? "open" : task == null ? "capture" + flags : "revise" + task;
        Intent intent = command(c, open ? MainActivity.class : EditorActivity.class, action, id, space)
                .putExtra("id", task).putExtra("flags", flags);
        if (open) intent.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        else intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_MULTIPLE_TASK |
                Intent.FLAG_ACTIVITY_EXCLUDE_FROM_RECENTS);
        return PendingIntent.getActivity(c, 0, intent, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }

    private static PendingIntent action(Context c, String name, int id, String space, String task) {
        Intent intent = command(c, Action.class, name, id, space);
        if (task != null) {
            intent.setData(intent.getData().buildUpon().appendPath(task).build());
            intent.putExtra("task", task);
        }
        int mutability = "row".equals(name) ? (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0)
                : PendingIntent.FLAG_IMMUTABLE;
        return PendingIntent.getBroadcast(c, 0, intent, PendingIntent.FLAG_UPDATE_CURRENT | mutability);
    }

    private static int focus(List<Row> list, String task) {
        for (int i = 0; i < list.size(); ++i) if (list.get(i).id.equals(task)) return i;
        return 0;
    }

    private static int background(Kind kind, boolean glass) {
        switch (kind) {
            case LIST: return glass ? R.drawable.widget_card_glass : R.drawable.widget_card;
            case FOCUS: return glass ? R.drawable.focus_glass : R.drawable.focus;
            case PROGRESS: return glass ? R.drawable.progress_glass : R.drawable.progress;
            default: return glass ? R.drawable.pill_glass : R.drawable.pill;
        }
    }

    private static Bitmap bar(int done, int total) {
        Bitmap bitmap = Bitmap.createBitmap(800, 12, Bitmap.Config.ARGB_8888);
        Canvas canvas = new Canvas(bitmap);
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        paint.setColor(0xFF39675A);
        canvas.drawRoundRect(0, 0, 800, 12, 6, 6, paint);
        paint.setColor(0xFF81EBC1);
        if (done > 0) canvas.drawRoundRect(0, 0, done * 800f / total, 12, 6, 6, paint);
        return bitmap;
    }

    static RemoteViews build(Context c, Kind kind, int id, Board board, String space, boolean preview) {
        boolean landscape = c.getResources().getConfiguration().orientation == android.content.res.Configuration.ORIENTATION_LANDSCAPE;
        Bundle size = preview ? new Bundle() : AppWidgetManager.getInstance(c).getAppWidgetOptions(id);
        int width = size.getInt(landscape ? AppWidgetManager.OPTION_APPWIDGET_MAX_WIDTH : AppWidgetManager.OPTION_APPWIDGET_MIN_WIDTH,
                kind == Kind.PROGRESS ? 156 : 320);
        int height = size.getInt(landscape ? AppWidgetManager.OPTION_APPWIDGET_MIN_HEIGHT : AppWidgetManager.OPTION_APPWIDGET_MAX_HEIGHT,
                kind.height);
        return build(c, kind, id, board, space, preview, width, height);
    }

    static RemoteViews build(Context c, Kind kind, int id, Board board, String space, boolean preview, int width, int height) {
        Repository repo = Repository.get(c);
        boolean wideRing = width >= 220 && width > height * 1.25;
        int layout = kind.layout;
        if (preview && kind == Kind.LIST) layout = R.layout.preview_list;
        if (kind == Kind.PROGRESS && wideRing) layout = R.layout.widget_progress_wide;
        if (kind == Kind.CAPTURE && width > 406 && height > 58) layout = R.layout.widget_capture_wide;
        RemoteViews views = new RemoteViews(c.getPackageName(), layout);
        boolean feature = !preview && repo.prefs.getBoolean("feature" + id, false);
        if (!preview) views.setInt(android.R.id.background, "setBackgroundResource",
                background(kind, repo.prefs.getBoolean("glass" + id, false)));
        List<Row> tasks = board.tasks(space);
        boolean all = kind == Kind.PROGRESS && feature;
        if (all) {
            tasks.clear();
            for (Row r : board.rows.values()) if (!r.space() && !r.has(Board.TRASH)) tasks.add(r);
        }
        int total = tasks.size();
        tasks.removeIf(row -> row.has(Board.DONE));
        int done = total - tasks.size();
        String name = all ? c.getString(R.string.widget_all_spaces) : board.rows.get(space).text;
        views.setTextViewText(R.id.w_space, name);
        if (kind != Kind.CAPTURE) views.setTextViewText(R.id.w_count, c.getString(R.string.space_count, done, total));
        if (kind == Kind.LIST) {
            views.setImageViewBitmap(R.id.w_bar, bar(done, total));
            if (!preview) {
                views.setViewVisibility(R.id.w_sync, width < 232 || repo.account() == null ? View.GONE : View.VISIBLE);
                views.setOnClickPendingIntent(R.id.w_open, activity(c, id, space, null, 0, true));
                views.setOnClickPendingIntent(R.id.w_add, activity(c, id, space, null, 0, false));
                views.setOnClickPendingIntent(R.id.w_sync, action(c, "sync", id, space, null));
                views.setContentDescription(R.id.w_count, c.getString(R.string.widget_show));
                views.setOnClickPendingIntent(R.id.w_count, action(c, "filter", id, space, null));
                views.setTextViewText(R.id.w_empty, c.getString(total > 0 ? R.string.all_done : R.string.widget_none));
                views.setOnClickPendingIntent(R.id.w_empty, activity(c, id, space, null, 0, false));
                views.setRemoteAdapter(R.id.w_tasks, command(c, TasksService.class, "items", id, space));
                views.setEmptyView(R.id.w_tasks, R.id.w_empty);
                views.setPendingIntentTemplate(R.id.w_tasks, action(c, "row", id, space, null));
            }
        } else if (kind == Kind.PROGRESS) {
            views.setImageViewBitmap(R.id.w_ring, ProgressArt.ring(280, done, total));
            views.setContentDescription(R.id.w_ring, c.getString(R.string.widget_progress_desc, done, total));
            views.setViewVisibility(R.id.w_count, !wideRing && height < 117 ? View.GONE : View.VISIBLE);
            if (wideRing) {
                views.setTextViewText(R.id.w_remaining, c.getString(R.string.widget_count, total - done));
                views.setTextViewText(R.id.w_count, c.getString(R.string.widget_complete, done, total));
                if (!preview) views.setOnClickPendingIntent(R.id.w_remaining, activity(c, id, space, null, 0, true));
            }
            if (!preview) {
                PendingIntent open = activity(c, id, space, null, 0, true);
                views.setOnClickPendingIntent(R.id.w_ring, open);
                views.setOnClickPendingIntent(R.id.w_count, open);
            }
        } else if (kind == Kind.FOCUS) {
            if (feature) tasks.removeIf(r -> !r.has(Board.PIN));
            int position = focus(tasks, repo.prefs.getString("focus" + id, ""));
            Row task = tasks.isEmpty() ? null : tasks.get(position);
            views.setTextViewText(R.id.w_text, task != null ? task.text :
                    c.getString(feature ? R.string.widget_no_pinned : total == 0 ? R.string.edit_hint : R.string.all_done));
            views.setTextViewText(R.id.w_count, task == null ? "" :
                    c.getString(R.string.space_count, position + 1, tasks.size()));
            String next = c.getString(R.string.next), complete = c.getString(task == null ? R.string.add : R.string.complete);
            boolean compact = width < 238 * c.getResources().getConfiguration().fontScale;
            views.setTextViewText(R.id.w_complete, compact && task != null ? "" : complete);
            views.setTextViewText(R.id.w_next, compact ? "" : next);
            views.setContentDescription(R.id.w_next, next);
            views.setContentDescription(R.id.w_complete, complete);
            views.setViewVisibility(R.id.w_next, tasks.size() > 1 ? View.VISIBLE : View.GONE);
            views.setTextViewTextSize(R.id.w_text, android.util.TypedValue.COMPLEX_UNIT_SP,
                    height < 135 ? 16 : height >= 200 ? 23 : 20);
            views.setInt(R.id.w_text, "setMaxLines", height < 135 ? 1 : height > 203 ? 3 : 2);
            if (!preview) {
                PendingIntent edit = activity(c, id, space, task == null ? null : task.id, feature ? Board.PIN : 0, false);
                views.setOnClickPendingIntent(R.id.w_text, edit);
                views.setOnClickPendingIntent(R.id.w_complete, task == null ? edit : action(c, "done", id, space, task.id));
                views.setOnClickPendingIntent(R.id.w_next, action(c, "next", id, space, null));
                views.setOnClickPendingIntent(R.id.w_count, activity(c, id, space, null, 0, true));
            }
        } else if (!preview) {
            PendingIntent add = activity(c, id, space, null, 0, false);
            views.setOnClickPendingIntent(R.id.w_add, add);
            views.setOnClickPendingIntent(R.id.w_text, add);
            views.setOnClickPendingIntent(R.id.w_pin, activity(c, id, space, null, Board.PIN, false));
            views.setOnClickPendingIntent(R.id.w_later, activity(c, id, space, null, Board.LATER, false));
        }
        if (!preview) {
            views.setOnClickPendingIntent(R.id.w_space, !all && board.spaces().size() > 1 ?
                    action(c, "switch", id, space, null) : activity(c, id, space, null, 0, true));
        }
        return views;
    }

    public static final class Action extends BroadcastReceiver {
        @Override public void onReceive(Context c, Intent intent) {
            int id = intent.getIntExtra("widget", -1);
            AppWidgetManager manager = AppWidgetManager.getInstance(c);
            if (id < 0 || manager.getAppWidgetInfo(id) == null) return;
            Repository repo = Repository.get(c);
            String current = space(repo, id);
            if (!current.equals(intent.getStringExtra("space"))) return;
            String action = intent.getAction();
            if ("switch".equals(action)) {
                List<Row> spaces = repo.board().spaces();
                int index = focus(spaces, current);
                repo.prefs.edit().putString("space" + id, spaces.get((index + 1) % spaces.size()).id)
                        .remove("focus" + id).apply();
                refresh(c);
            } else if ("next".equals(action)) {
                List<Row> list = repo.board().tasks(current);
                boolean pinned = repo.prefs.getBoolean("feature" + id, false);
                list.removeIf(row -> row.has(Board.DONE) || (pinned && !row.has(Board.PIN)));
                if (list.isEmpty()) return;
                int index = focus(list, repo.prefs.getString("focus" + id, ""));
                repo.prefs.edit().putString("focus" + id, list.get((index + 1) % list.size()).id).apply();
                update(c, manager, Kind.FOCUS, id);
            } else if ("filter".equals(action)) {
                String key = "feature" + id;
                repo.prefs.edit().putBoolean(key, !repo.prefs.getBoolean(key, false)).apply();
                update(c, manager, Kind.LIST, id);
            } else if ("sync".equals(action)) {
                // Keep the process alive for a short background sync. Release the
                // receiver before the broadcast deadline even on a slow connection.
                PendingResult pending = goAsync();
                android.os.Handler main = new android.os.Handler(android.os.Looper.getMainLooper());
                java.util.concurrent.atomic.AtomicBoolean done = new java.util.concurrent.atomic.AtomicBoolean();
                Runnable release = () -> { if (!done.getAndSet(true)) pending.finish(); };
                main.postDelayed(release, 8000);
                repo.sync(true, retry -> {
                    main.removeCallbacks(release);
                    Toast.makeText(c, repo.status(), Toast.LENGTH_SHORT).show();
                    release.run();
                });
            } else if ("row".equals(action) || "done".equals(action)) {
                String task = intent.getStringExtra("task");
                Row row = repo.board().task(task);
                if (row == null || !row.parent.equals(current) || row.has(Board.TRASH)) return;
                boolean wanted = "done".equals(action) || intent.getBooleanExtra("checked", false);
                if (wanted != row.has(Board.DONE)) repo.change(board -> board.task(task).flags ^= Board.DONE);
            }
        }
    }
}
