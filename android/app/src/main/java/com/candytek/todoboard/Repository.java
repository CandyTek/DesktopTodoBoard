package com.candytek.todoboard;

import android.content.Context;
import android.content.SharedPreferences;
import android.net.ConnectivityManager;
import android.os.Handler;
import android.os.Looper;
import android.text.format.DateFormat;
import android.widget.Toast;

import java.io.IOException;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Local edits commit first. Network work runs against an immutable snapshot. */
final class Repository {
    interface Listener { void onChange(); }
    interface Change { void run(Board draft); }
    interface Completion { void finish(boolean retry); }

    static Repository get(Context context) {
        return ((BoardApplication) context.getApplicationContext()).repository();
    }

    private static final String BOARD = "board.json", CACHE = "webdav.state";
    private final Context context;
    private final ExecutorService network = Executors.newSingleThreadExecutor();
    private final Handler main = new Handler(Looper.getMainLooper());
    private final List<Listener> listeners = new ArrayList<>();
    private final List<Completion> waiting = new ArrayList<>();
    private final Runnable debounce = () -> sync(false, null);
    final SharedPreferences prefs;
    private volatile Board data;
    private volatile Account account;
    private boolean running, changedDuringSync, broken, failed;
    private String status;

    Repository(BoardApplication app) {
        context = app;
        prefs = app.getSharedPreferences("board", Context.MODE_PRIVATE);
        status = prefs.getString("status", "");
        failed = prefs.getBoolean("failed", false);
        try {
            String existing = Files.read(app, BOARD);
            if (existing == null) {
                if (Files.exists(app, CACHE)) throw new IOException("Missing synchronized board");
                data = new Board();
                data.add("-", app.getString(R.string.default_space), 0);
                Files.write(app, BOARD, data.encode());
            } else data = Board.decode(existing);
        } catch (Exception invalid) {
            broken = true;
            data = new Board();
            data.add("-", app.getString(R.string.default_space), 0);
            failed = true;
            status = app.getString(R.string.storage_error);
        }
        try {
            account = Account.load(app);
        } catch (Exception invalid) {
            failed = true;
            status = app.getString(R.string.account_error);
        }
    }

    Board board() { return data; }
    String active() { return data.resolve(prefs.getString("active", "")); }
    Account account() { return account; }
    boolean running() { return running; }
    boolean failed() { return failed; }
    boolean broken() { return broken; }
    boolean automatic() { return account != null && account.automatic && !broken; }

    String status() {
        if (running) return context.getString(R.string.syncing);
        if (!status.isEmpty()) return status;
        return context.getString(account == null ? R.string.offline : R.string.ready);
    }

    void listen(Listener listener) { listeners.add(listener); }
    void remove(Listener listener) { listeners.remove(listener); }

    void select(String id) {
        if (!data.isSpace(id)) return;
        prefs.edit().putString("active", id).apply();
        notifyViews(true);
    }

    private void notifyViews(boolean widgets) {
        for (Listener listener : new ArrayList<>(listeners)) listener.onChange();
        if (widgets) Widgets.refresh(context);
    }

    boolean change(Change operation) {
        if (broken) {
            Toast.makeText(context, R.string.storage_error, Toast.LENGTH_LONG).show();
            return false;
        }
        try {
            Board next = data.copy();
            operation.run(next);
            next.validate();
            if (next.rows.equals(data.rows)) return true;
            Files.write(context, BOARD, next.encode());
            data = next;
        } catch (Exception error) {
            Toast.makeText(context, R.string.save_error, Toast.LENGTH_LONG).show();
            return false;
        }
        if (running) changedDuringSync = true;
        if (automatic()) scheduleEdit();
        notifyViews(true);
        return true;
    }

    private void scheduleEdit() {
        main.removeCallbacks(debounce);
        main.postDelayed(debounce, 8000);
        SyncJob.afterEdit(context, account.unmetered);
    }

    void configure(Account next) throws Exception {
        if (running) throw new IllegalStateException("Sync in progress");
        if (next == null) Account.forget(context);
        else next.save(context);
        if (next == null || account == null || !account.key.equals(next.key)) Files.delete(context, CACHE);
        account = next;
        main.removeCallbacks(debounce);
        status = "";
        failed = false;
        prefs.edit().remove("status").remove("failed").remove("last").apply();
        SyncJob.configure(context, automatic(), account != null && account.unmetered);
        notifyViews(true);
    }

    void foreground() {
        if (!automatic()) return;
        long age = System.currentTimeMillis() - prefs.getLong("last", 0);
        if (age > 60000 || age < 0) sync(false, null);
    }

    private boolean networkAllowed(boolean manual, Account settings) {
        return manual || !settings.unmetered || !context.getSystemService(ConnectivityManager.class).isActiveNetworkMetered();
    }

    void sync(boolean manual, Completion callback) {
        if (account == null || broken || (!manual && !automatic()) || !networkAllowed(manual, account)) {
            if (callback != null) callback.finish(false);
            return;
        }
        if (callback != null) waiting.add(callback);
        if (running) return;
        main.removeCallbacks(debounce);
        running = true;
        changedDuringSync = false;
        notifyViews(false);
        Board sent = data;
        Account credentials = account;
        network.execute(() -> {
            try {
                String cache = Files.read(context, CACHE);
                Delta.State base = cache == null ? new Delta.State() : Delta.State.decode(credentials.key, cache);
                // Recheck before each request if Wi-Fi disappears mid-sync.
                WebDav http = new WebDav(credentials, () -> networkAllowed(manual, credentials));
                Delta.State state = Delta.sync(http, base, sent);
                String updated = base.parts.equals(state.parts) && base.tag.equals(state.tag)
                        ? null : state.encode(credentials.key);
                main.post(() -> accept(sent, state.board, updated, http, base.parts.isEmpty()));
            } catch (Delta.Failure error) {
                int code = error.code;
                boolean retry = code == 408 || code == 409 || code == 429 || code >= 500;
                int message = code == 403 || code == 401 ? R.string.auth_error :
                        code == 428 ? R.string.tag_error : R.string.dav_error;
                main.post(() -> finish(context.getString(message) + " · HTTP " + code, true, retry));
            } catch (IOException error) {
                main.post(() -> finish(context.getString(R.string.network_error), true, true));
            } catch (Exception error) {
                main.post(() -> finish(context.getString(R.string.sync_error), true, false));
            }
        });
    }

    private void accept(Board sent, Board remote, String cache, WebDav http, boolean first) {
        try {
            Board next = Delta.rebase(sent, data, remote, first);
            if (!data.rows.equals(next.rows)) {
                Files.write(context, BOARD, next.encode());
                data = next;
            }
            if (cache != null) Files.write(context, CACHE, cache);
            String time = DateFormat.format("HH:mm", new Date()).toString();
            finish(context.getString(R.string.synced, time, http.sent, http.received), false, false);
        } catch (Exception error) {
            finish(context.getString(R.string.sync_error), true, false);
        }
    }

    private void finish(String message, boolean error, boolean retry) {
        running = false;
        status = message;
        failed = error;
        prefs.edit().putString("status", message).putBoolean("failed", error)
                .putLong("last", System.currentTimeMillis()).apply();
        for (Completion callback : new ArrayList<>(waiting)) callback.finish(retry);
        waiting.clear();
        if (changedDuringSync && automatic()) scheduleEdit();
        else if (!error) SyncJob.clearEdit(context);
        notifyViews(true);
    }
}
