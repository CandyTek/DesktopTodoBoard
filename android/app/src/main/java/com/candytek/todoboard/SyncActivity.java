package com.candytek.todoboard;

import android.app.Activity;
import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;
import android.widget.EditText;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

public final class SyncActivity extends Activity implements Repository.Listener {
    private Repository repo;
    private EditText url, user, password;
    private Switch automatic, unmetered;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        Ui.toolbar(this, R.layout.sync, R.string.sync_title);
        repo = Repository.get(this);
        url = findViewById(R.id.url);
        user = findViewById(R.id.user);
        password = findViewById(R.id.password);
        automatic = findViewById(R.id.auto);
        unmetered = findViewById(R.id.unmetered);
        automatic.setOnCheckedChangeListener((button, enabled) -> unmetered.setEnabled(enabled));
        fill();
        findViewById(R.id.sync_now).setOnClickListener(v -> repo.sync(true, null));
        findViewById(R.id.save).setOnClickListener(v -> save());
        findViewById(R.id.disconnect).setOnClickListener(v -> Ui.confirm(this, R.string.disconnect,
                getString(R.string.disconnect_confirm), () -> {
                    try {
                        repo.configure(null);
                        fill();
                    } catch (Exception error) {
                        Toast.makeText(this, R.string.account_error, Toast.LENGTH_LONG).show();
                    }
                }));
    }

    private void fill() {
        Account account = repo.account();
        url.setText(account == null ? Account.DEFAULT : account.url);
        url.setSelection(0);
        user.setText(account == null ? "" : account.user);
        password.setText("");
        password.setHint(account == null ? R.string.app_password : R.string.saved_password);
        automatic.setChecked(account == null || account.automatic);
        unmetered.setChecked(account != null && account.unmetered);
        unmetered.setEnabled(automatic.isChecked());
    }

    private void save() {
        Ui.keyboard(password, false);
        Account old = repo.account();
        String location = url.getText().toString().trim();
        if (!location.endsWith("/")) location += "/";
        if ("https://dav.jianguoyun.com/dav/".equals(location)) location = Account.DEFAULT;
        String username = user.getText().toString().trim();
        boolean same = old != null && old.url.equals(location) && old.user.equals(username);
        String secret = password.getText().toString();
        if (same && secret.isEmpty()) secret = old.password;
        try {
            Account account = new Account(location, username, secret, same ? old.key : Board.id(),
                    automatic.isChecked(), unmetered.isChecked());
            repo.configure(account);
            fill();
            repo.sync(true, null);
        } catch (IllegalArgumentException error) {
            Toast.makeText(this, R.string.invalid_account, Toast.LENGTH_LONG).show();
        } catch (Exception error) {
            Toast.makeText(this, R.string.account_error, Toast.LENGTH_LONG).show();
        }
    }

    @Override protected void onStart() {
        super.onStart();
        repo.listen(this);
        onChange();
    }

    @Override protected void onStop() {
        repo.remove(this);
        super.onStop();
    }

    @Override public void onChange() {
        TextView status = findViewById(R.id.status);
        status.setText(repo.status());
        status.setTextColor(repo.failed() && !repo.running() ? 0xFFFFC9B1 : 0xFFFFFFFF);
        for (int id : new int[]{R.id.save, R.id.sync_now, R.id.disconnect}) {
            View action = findViewById(id);
            action.setEnabled(!repo.running());
            action.setAlpha(repo.running() ? .58f : 1f);
            if (id != R.id.save) action.setVisibility(repo.account() == null ? View.GONE : View.VISIBLE);
        }
    }
}
