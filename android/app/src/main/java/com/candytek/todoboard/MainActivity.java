package com.candytek.todoboard;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.BaseAdapter;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.PopupMenu;
import android.widget.TextView;
import android.widget.Toast;

import com.rc.updater.Updater;

import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Locale;

import static com.candytek.todoboard.Board.Row;

public final class MainActivity extends Activity implements Repository.Listener {
    private static final int EXPORT = 42, IMPORT = 43;
    private static final int[] TITLES = {R.string.pin, R.string.progress, R.string.later, R.string.completed};
    private static final int[] SYMBOLS = {R.drawable.ic_pin, R.drawable.ic_active, R.drawable.ic_later, R.drawable.ic_done};
    private static final int[] COLORS = {R.color.amber, R.color.accent, R.color.lavender, R.color.muted};
    private final Tasks adapter = new Tasks();
    private final Handler handler = new Handler(Looper.getMainLooper());
    private Repository repo;
    private EditText query;
    private ListView list;
    private boolean wide;
    private int folded;
    private String current;
    private final Runnable poll = new Runnable() {
        @Override public void run() {
            repo.foreground();
            handler.postDelayed(this, 300000);
        }
    };

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        repo = Repository.get(this);
        Ui.layout(this, R.layout.main, 1080);
        findViewById(R.id.hero).setClipToOutline(true);
        int width = getResources().getConfiguration().screenWidthDp;
        wide = width >= 800;
        if (wide) {
            ((LinearLayout) findViewById(R.id.frame)).setOrientation(LinearLayout.HORIZONTAL);
            findViewById(R.id.side).setLayoutParams(new LinearLayout.LayoutParams(Ui.dp(this, 346), -1));
            findViewById(R.id.content).setLayoutParams(new LinearLayout.LayoutParams(0, -1, 1));
            findViewById(R.id.content).setPadding(0, Ui.dp(this, 8), 0, 0);
            findViewById(R.id.navigation).setVisibility(View.VISIBLE);
        } else if (getResources().getConfiguration().screenHeightDp < 500) {
            findViewById(R.id.hero).getLayoutParams().height = Ui.dp(this, 90);
        }
        list = findViewById(R.id.tasks);
        list.setAdapter(adapter);
        new TaskDrag(list, repo);
        list.setEmptyView(findViewById(R.id.empty));
        query = findViewById(R.id.query);
        query.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            @Override public void onTextChanged(CharSequence s, int start, int before, int count) {}
            @Override public void afterTextChanged(Editable s) { onChange(); }
        });
        folded = repo.prefs.getInt("folded", 8);
        findViewById(R.id.cloud).setOnClickListener(v -> openSync());
        findViewById(R.id.status).setOnClickListener(v -> openSync());
        findViewById(R.id.gallery).setOnClickListener(v -> startActivity(new Intent(this, GalleryActivity.class)));
        findViewById(R.id.menu).setOnClickListener(this::menu);
        findViewById(R.id.switcher).setOnClickListener(v -> workspaceDialog());
        findViewById(R.id.new_space).setOnClickListener(v -> nameSpace(null));
        findViewById(R.id.add).setOnClickListener(v -> openEditor(null));
        findViewById(R.id.search).setOnClickListener(v -> search(query.getVisibility() != View.VISIBLE));
        findViewById(R.id.empty_desc).setOnClickListener(v -> {
            if (repo.account() == null) openSync();
            else repo.sync(true, retry -> Toast.makeText(this, repo.status(), Toast.LENGTH_LONG).show());
        });
        if (saved == null) {
            selectIntent(getIntent());
            Updater.auto(this);
        } else if (saved.getBoolean("search")) search(true);
    }

    private void selectIntent(Intent intent) {
        String space = intent.getStringExtra("space");
        if (repo.board().isSpace(space)) repo.select(space);
    }

    @Override protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        selectIntent(intent);
        search(false);
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        state.putBoolean("search", query.getVisibility() == View.VISIBLE);
        super.onSaveInstanceState(state);
    }

    @Override protected void onStart() {
        super.onStart();
        repo.listen(this);
        onChange();
        poll.run();
    }

    @Override protected void onStop() {
        handler.removeCallbacks(poll);
        repo.remove(this);
        super.onStop();
    }

    @Override public void onBackPressed() {
        if (query.getVisibility() == View.VISIBLE) search(false);
        else super.onBackPressed();
    }

    private void search(boolean visible) {
        query.setVisibility(visible ? View.VISIBLE : View.GONE);
        if (!visible) query.setText("");
        ((ImageView) findViewById(R.id.search)).setImageResource(visible ? R.drawable.ic_close : R.drawable.ic_search);
        Ui.keyboard(query, visible);
        onChange();
    }

    private void openSync() { startActivity(new Intent(this, SyncActivity.class)); }

    private void openEditor(String id) {
        startActivity(new Intent(this, EditorActivity.class).putExtra("space", repo.active()).putExtra("id", id));
    }

    @Override public void onChange() {
        Board board = repo.board();
        String space = repo.active();
        List<Row> tasks = board.tasks(space);
        int done = 0;
        for (Row row : tasks) if (row.has(Board.DONE)) ++done;
        ((ProgressArt) findViewById(R.id.art)).setProgress(done, tasks.size());
        ((TextView) findViewById(R.id.name)).setText(board.rows.get(space).text);
        ((TextView) findViewById(R.id.summary)).setText(tasks.size() == done && done != 0 ?
                getString(R.string.done_all) : getString(R.string.remaining, tasks.size() - done, done));
        ((ImageView) findViewById(R.id.cloud)).setColorFilter(getColor(repo.failed() ? R.color.coral :
                repo.account() == null ? R.color.ink : R.color.accent));
        findViewById(R.id.cloud).setContentDescription(getString(R.string.sync_title) + " · " + repo.status());
        if (wide) updateSidebar(board, space);
        String filter = query.getText().toString().trim().toLowerCase(Locale.ROOT);
        boolean searching = !filter.isEmpty();
        adapter.items.clear();
        for (int group = 0; group < 4; ++group) {
            List<Row> matches = new ArrayList<>();
            for (Row t : tasks) if (t.group() == group && (!searching ||
                    t.text.toLowerCase(Locale.ROOT).contains(filter))) matches.add(t);
            if (matches.isEmpty()) continue;
            adapter.items.add(new Section(group, matches.size()));
            if (searching || (folded & (1 << group)) == 0) adapter.items.addAll(matches);
        }
        ((TextView) findViewById(R.id.empty_title)).setText(repo.broken() ? R.string.storage_error :
                searching ? R.string.no_results : R.string.empty_title);
        findViewById(R.id.empty_desc).setVisibility(searching || repo.broken() ? View.GONE : View.VISIBLE);
        ((TextView) findViewById(R.id.empty_desc)).setText(repo.account() == null ?
                R.string.empty_desc : R.string.empty_sync);
        adapter.notifyDataSetChanged();
        if (!space.equals(current)) list.setSelection(0);
        current = space;
    }

    private void updateSidebar(Board board, String space) {
        LinearLayout area = findViewById(R.id.space_list);
        area.removeAllViews();
        for (Row row : board.spaces()) {
            TextView text = new TextView(this);
            boolean active = space.equals(row.id);
            text.setText(row.text);
            text.setMaxLines(1);
            text.setEllipsize(android.text.TextUtils.TruncateAt.END);
            text.setGravity(Gravity.CENTER_VERTICAL);
            text.setPadding(Ui.dp(this, 16), 0, Ui.dp(this, 12), 0);
            text.setTextSize(16);
            text.setTypeface(null, active ? Typeface.BOLD : Typeface.NORMAL);
            text.setTextColor(getColor(active ? R.color.accent : R.color.ink));
            if (active) text.setBackgroundResource(R.drawable.selected);
            text.setCompoundDrawablesWithIntrinsicBounds(R.drawable.ic_folder, 0, 0, 0);
            text.setCompoundDrawablePadding(Ui.dp(this, 12));
            text.setOnClickListener(v -> repo.select(row.id));
            area.addView(text, new LinearLayout.LayoutParams(-1, Ui.dp(this, 52)));
        }
        ((TextView) findViewById(R.id.status)).setText(repo.status());
    }

    private void menu(View anchor) {
        PopupMenu popup = new PopupMenu(this, anchor);
        String space = repo.active();
        add(popup, R.string.new_space, () -> nameSpace(null));
        add(popup, R.string.rename, () -> nameSpace(space));
        if (repo.board().spaces().size() > 1)
            add(popup, R.string.delete_space, () -> Ui.confirm(this, R.string.delete_space,
                    getString(R.string.space_confirm, repo.board().rows.get(space).text),
                    () -> repo.change(board -> board.deleteSpace(space))));
        add(popup, R.string.trash, () -> trash(space));
        if (repo.account() != null) add(popup, R.string.sync_now, () -> repo.sync(true, retry ->
                Toast.makeText(this, repo.status(), Toast.LENGTH_LONG).show()));
        if (!repo.broken()) {
            add(popup, R.string.export, () -> startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT)
                    .setType("application/json").putExtra(Intent.EXTRA_TITLE, "board.json")
                    .addCategory(Intent.CATEGORY_OPENABLE), EXPORT));
            add(popup, R.string.import_json, () -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                    .setType("*/*").putExtra(Intent.EXTRA_MIME_TYPES, new String[]{"application/json", "text/plain",
                            "application/octet-stream"}).addCategory(Intent.CATEGORY_OPENABLE), IMPORT));
        }
        add(popup, R.string.app_updates, () -> startActivity(new Intent(this, UpdateSettingsActivity.class)));
        popup.show();
    }

    private static void add(PopupMenu menu, int label, Runnable action) {
        menu.getMenu().add(label).setOnMenuItemClickListener(item -> { action.run(); return true; });
    }

    @Override protected void onActivityResult(int request, int result, Intent intent) {
        super.onActivityResult(request, result, intent);
        if ((request != EXPORT && request != IMPORT) || result != RESULT_OK || intent == null || repo.broken()) return;
        Uri uri = intent.getData();
        if (uri == null) return;
        Board snapshot = repo.board();
        new Thread(() -> {
            try {
                if (request == EXPORT) {
                    byte[] bytes = snapshot.encode(false).getBytes(StandardCharsets.UTF_8);
                    try (OutputStream out = getContentResolver().openOutputStream(uri, "wt")) {
                        out.write(bytes);
                    }
                    runOnUiThread(() -> Toast.makeText(this, R.string.exported, Toast.LENGTH_SHORT).show());
                } else {
                    Board source;
                    try (InputStream in = getContentResolver().openInputStream(uri)) {
                        source = Board.decode(Files.decode(Files.bytes(in, Board.MAX_BLOCK * 2)));
                    }
                    runOnUiThread(() -> confirmImport(source));
                }
            } catch (Exception error) {
                runOnUiThread(() -> Toast.makeText(this, request == IMPORT ? R.string.import_error :
                        R.string.save_error, Toast.LENGTH_LONG).show());
            }
        }, "board-backup").start();
    }

    private void confirmImport(Board source) {
        if (isFinishing() || isDestroyed()) return;
        int spaces = source.spaces().size();
        String message = getString(R.string.import_confirm, spaces, source.rows.size() - spaces);
        Ui.confirm(this, R.string.import_copy, message, () -> {
            String[] first = new String[1];
            if (repo.change(board -> first[0] = board.importCopy(source))) {
                search(false);
                repo.select(first[0]);
                Toast.makeText(this, R.string.imported, Toast.LENGTH_SHORT).show();
            }
        });
    }

    private void workspaceDialog() {
        List<Row> spaces = repo.board().spaces();
        String[] labels = new String[spaces.size()];
        int selected = 0;
        for (int i = 0; i < spaces.size(); i++) {
            labels[i] = spaces.get(i).text;
            if (spaces.get(i).id.equals(repo.active())) selected = i;
        }
        new AlertDialog.Builder(this).setTitle(R.string.spaces).setSingleChoiceItems(labels, selected, (dialog, i) -> {
            repo.select(spaces.get(i).id);
            dialog.dismiss();
        }).setPositiveButton(R.string.new_space, (dialog, i) -> nameSpace(null))
                .setNegativeButton(R.string.rename, (dialog, i) -> nameSpace(repo.active())).show();
    }

    private void nameSpace(String id) {
        EditText input = new EditText(this);
        input.setSingleLine();
        if (id != null) { input.setText(repo.board().rows.get(id).text); input.selectAll(); }
        int pad = Ui.dp(this, 22);
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle(id == null ? R.string.new_space : R.string.rename)
                .setPositiveButton(R.string.save, null).setNegativeButton(R.string.cancel, null).create();
        dialog.setView(input, pad, 0, pad, 0);
        dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        dialog.show();
        input.requestFocus();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v -> {
            String name = input.getText().toString().trim();
            boolean duplicate = name.isEmpty();
            for (Row row : repo.board().spaces()) if (!row.id.equals(id) && row.text.equals(name)) duplicate = true;
            if (duplicate) { input.setError(getString(R.string.space_invalid)); return; }
            String[] next = {id};
            if (repo.change(board -> {
                if (id == null) next[0] = board.add("-", name, 0).id;
                else board.rows.get(id).text = name;
            })) {
                repo.select(next[0]);
                dialog.dismiss();
            }
        });
    }

    private void trash(String space) {
        List<Row> rows = repo.board().ordered(space, true);
        Collections.reverse(rows);
        if (rows.isEmpty()) { Toast.makeText(this, R.string.trash_empty, Toast.LENGTH_SHORT).show(); return; }
        String[] names = new String[rows.size()];
        for (int i = 0; i < names.length; i++) names[i] = rows.get(i).text;
        new AlertDialog.Builder(this).setTitle(R.string.trash_restore).setItems(names, (d, i) -> {
            if (repo.change(board -> board.trash(board.task(rows.get(i).id), false)))
                Toast.makeText(this, R.string.restored, Toast.LENGTH_SHORT).show();
        }).setNegativeButton(R.string.close, null).show();
    }

    private void toggle(String id, int flag) {
        repo.change(board -> board.task(id).flags ^= flag);
    }

    private void options(View anchor, Row row) {
        PopupMenu popup = new PopupMenu(this, anchor);
        String id = row.id;
        add(popup, R.string.edit_task, () -> openEditor(id));
        if (!row.has(Board.DONE)) {
            add(popup, row.has(Board.PIN) ? R.string.unpin : R.string.pin, () -> toggle(id, Board.PIN));
            if (!row.has(Board.PIN))
                add(popup, row.has(Board.LATER) ? R.string.progress : R.string.later, () -> toggle(id, Board.LATER));
        }
        add(popup, R.string.up, () -> repo.change(board -> board.move(board.task(id), -1)));
        add(popup, R.string.down, () -> repo.change(board -> board.move(board.task(id), 1)));
        if (repo.board().spaces().size() > 1)
            add(popup, R.string.move, () -> Ui.chooseSpace(this, repo.board(),
                    space -> repo.change(board -> board.transfer(board.task(id), space))));
        add(popup, R.string.remove, () -> Ui.confirm(this, R.string.remove, getString(R.string.trash_confirm,
                row.text.length() > 90 ? row.text.substring(0, 90) + "…" : row.text), () -> {
            if (repo.change(board -> board.trash(board.task(id), true)))
                Toast.makeText(this, R.string.removed, Toast.LENGTH_SHORT).show();
        }));
        popup.show();
    }

    private static class Section {
        final int group, count;
        Section(int group, int count) { this.group = group; this.count = count; }
    }

    private final class Tasks extends BaseAdapter {
        final List<Object> items = new ArrayList<>();
        @Override public int getCount() { return items.size(); }
        @Override public Object getItem(int i) { return items.get(i); }
        @Override public long getItemId(int i) { return i; }
        @Override public int getViewTypeCount() { return 2; }
        @Override public int getItemViewType(int i) { return items.get(i) instanceof Section ? 0 : 1; }

        @Override public View getView(int i, View reuse, ViewGroup parent) {
            boolean header = getItemViewType(i) == 0;
            View v = reuse != null ? reuse : getLayoutInflater().inflate(header ? R.layout.section : R.layout.task, parent, false);
            if (header) {
                Section section = (Section) items.get(i);
                int group = section.group;
                ImageView icon = v.findViewById(R.id.symbol);
                icon.setImageResource(SYMBOLS[group]);
                icon.setColorFilter(getColor(COLORS[group]));
                ((TextView) v.findViewById(R.id.title)).setText(TITLES[group]);
                ((TextView) v.findViewById(R.id.count)).setText(java.text.NumberFormat.getIntegerInstance().format(section.count));
                v.findViewById(R.id.arrow).setRotation((folded & (1 << group)) == 0 ? 0 : -90);
                v.setOnClickListener(button -> {
                    folded ^= 1 << group;
                    repo.prefs.edit().putInt("folded", folded).apply();
                    onChange();
                });
            } else {
                Row task = (Row) items.get(i);
                Ui.card(v, getItemViewType(i - 1) == 0, i == items.size() - 1 || getItemViewType(i + 1) == 0);
                boolean done = task.has(Board.DONE);
                TextView text = v.findViewById(R.id.text);
                text.setText(task.text);
                text.setTextColor(getColor(done ? R.color.muted : R.color.ink));
                text.setPaintFlags(done ? text.getPaintFlags() | Paint.STRIKE_THRU_TEXT_FLAG :
                        text.getPaintFlags() & ~Paint.STRIKE_THRU_TEXT_FLAG);
                ImageView check = v.findViewById(R.id.toggle);
                check.setImageResource(done ? R.drawable.ic_done : R.drawable.ic_circle);
                check.setColorFilter(done ? getColor(R.color.accent) : 0xFF82A198);
                check.setOnClickListener(button -> toggle(task.id, Board.DONE));
                v.findViewById(R.id.options).setOnClickListener(button -> options(button, task));
                v.setOnClickListener(button -> openEditor(task.id));
                v.setOnLongClickListener(button -> TaskDrag.start(button, task));
            }
            return v;
        }
    }
}
