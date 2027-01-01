package com.candytek.todoboard;

import android.app.Activity;
import android.os.Bundle;
import android.view.Gravity;
import android.view.WindowManager;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.TextView;
import android.widget.Toast;

public final class EditorActivity extends Activity {
    private Repository repo;
    private EditText input;
    private CheckBox pin, later;
    private String id, space, initialText, initialSpace;
    private int initialFlags;

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        repo = Repository.get(this);
        setContentView(R.layout.editor);
        int width = getResources().getConfiguration().screenWidthDp;
        getWindow().setLayout(Ui.dp(this, Math.min(width - 24, 510)), WindowManager.LayoutParams.WRAP_CONTENT);
        if (width < 600) {
            getWindow().setGravity(Gravity.BOTTOM);
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.y = Ui.dp(this, 12);
            getWindow().setAttributes(lp);
        }
        id = saved == null ? getIntent().getStringExtra("id") : saved.getString("id");
        Board board = repo.board();
        Board.Row task = board.task(id);
        if (saved == null && id != null && (task == null || task.has(Board.TRASH))) {
            Toast.makeText(this, R.string.stale, Toast.LENGTH_LONG).show();
            finish();
            return;
        }
        space = task == null ? board.resolve(getIntent().getStringExtra("space")) : task.parent;
        initialFlags = task == null ? getIntent().getIntExtra("flags", 0) : task.flags;
        initialSpace = space;
        initialText = task == null ? "" : task.text;
        if (saved != null) {
            initialSpace = saved.getString("initialSpace");
            initialText = saved.getString("initialText");
            initialFlags = saved.getInt("initialFlags");
            space = board.resolve(saved.getString("space"));
        }
        input = findViewById(R.id.input);
        input.setText(initialText);
        input.setSelection(input.length());
        pin = findViewById(R.id.pin);
        later = findViewById(R.id.later);
        pin.setChecked((initialFlags & Board.PIN) != 0);
        later.setChecked((initialFlags & Board.LATER) != 0);
        ((TextView) findViewById(R.id.title)).setText(task == null ? R.string.new_task : R.string.edit_task);
        ((TextView) findViewById(R.id.save)).setText(task == null ? R.string.add : R.string.save);
        TextView target = findViewById(R.id.space);
        target.setText(board.rows.get(space).text);
        target.setOnClickListener(view -> Ui.chooseSpace(this, repo.board(), selected -> {
            space = selected;
            target.setText(repo.board().rows.get(selected).text);
        }));
        findViewById(R.id.close).setOnClickListener(v -> finish());
        findViewById(R.id.save).setOnClickListener(v -> save());
        Ui.keyboard(input, true);
    }

    @Override protected void onSaveInstanceState(Bundle out) {
        out.putString("id", id);
        out.putString("space", space);
        out.putString("initialSpace", initialSpace);
        out.putString("initialText", initialText);
        out.putInt("initialFlags", initialFlags);
        super.onSaveInstanceState(out);
    }

    private void save() {
        String text = input.getText().toString().trim();
        if (text.isEmpty()) { input.setError(getString(R.string.edit_hint)); return; }
        int flags = (pin.isChecked() ? Board.PIN : 0) | (later.isChecked() ? Board.LATER : 0);
        Board.Row current = repo.board().task(id);
        if (!repo.board().isSpace(space) || (id != null && (current == null || current.has(Board.TRASH)
                || (!initialText.equals(current.text) && !text.equals(initialText) && !text.equals(current.text))))) {
            // Preserve the draft and let the user explicitly save it as a new item.
            space = repo.board().resolve(space);
            id = null;
            ((TextView) findViewById(R.id.title)).setText(R.string.new_task);
            ((TextView) findViewById(R.id.space)).setText(repo.board().rows.get(space).text);
            ((TextView) findViewById(R.id.save)).setText(R.string.add);
            input.setError(getString(R.string.keep_copy));
            return;
        }
        if (repo.change(board -> {
            if (id == null) board.add(space, text, flags);
            else {
                Board.Row row = board.task(id);
                if (!text.equals(initialText)) row.text = text;
                int mask = (flags ^ initialFlags) & (Board.PIN | Board.LATER);
                row.flags = (row.flags & ~mask) | (flags & mask);
                if (!space.equals(initialSpace)) board.transfer(row, space);
            }
        })) finish();
    }
}
