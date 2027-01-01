package com.candytek.todoboard;

import android.app.Activity;
import android.content.SharedPreferences;
import android.os.Bundle;
import android.preference.PreferenceManager;
import android.text.format.DateUtils;
import android.widget.RadioGroup;
import android.widget.Switch;
import android.widget.TextView;

import com.rc.updater.Updater;

/** Keep release preferences separate from the board, account and sync scheduler. */
@SuppressWarnings("deprecation")
public final class UpdateSettingsActivity extends Activity {
    private static final String PREVIEW = "app_update_preview";
    private static final String FALLBACK = "app_update_fallback";
    private SharedPreferences preferences;
    private final SharedPreferences.OnSharedPreferenceChangeListener changes = (prefs, key) -> lastCheck();

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        Ui.toolbar(this, R.layout.updates, R.string.app_updates);
        preferences = PreferenceManager.getDefaultSharedPreferences(this);
        ((TextView) findViewById(R.id.installed)).setText(Updater.installed(this));
        findViewById(R.id.check_updates).setOnClickListener(v -> Updater.check(this));
        findViewById(R.id.releases).setOnClickListener(v -> BoardApplication.openPage(this,
                "https://github.com/" + BoardApplication.REPOSITORY + "/releases"));

        RadioGroup frequency = findViewById(R.id.frequency);
        Updater.Frequency value = Updater.frequency();
        frequency.check(value == Updater.Frequency.DAILY ? R.id.daily :
                value == Updater.Frequency.WEEKLY ? R.id.weekly : R.id.manual);
        frequency.setOnCheckedChangeListener((group, id) -> Updater.setFrequency(
                id == R.id.daily ? Updater.Frequency.DAILY :
                id == R.id.weekly ? Updater.Frequency.WEEKLY : Updater.Frequency.NEVER));
        bind(R.id.preview_updates, PREVIEW);
        bind(R.id.fallback_updates, FALLBACK);
    }

    private void bind(int id, String key) {
        Switch toggle = findViewById(id);
        toggle.setChecked(preferences.getBoolean(key, false));
        toggle.setOnCheckedChangeListener((view, enabled) -> preferences.edit().putBoolean(key, enabled).apply());
    }

    @Override protected void onStart() {
        super.onStart();
        preferences.registerOnSharedPreferenceChangeListener(changes);
        lastCheck();
    }

    @Override protected void onStop() {
        preferences.unregisterOnSharedPreferenceChangeListener(changes);
        super.onStop();
    }

    private void lastCheck() {
        long at = preferences.getLong(preferences.getBoolean(PREVIEW, false)
                ? "app_update_at_preview" : "app_update_at", 0);
        TextView status = findViewById(R.id.last_check);
        if (at == 0) {
            status.setText(R.string.never_checked);
        } else {
            String time = DateUtils.formatDateTime(this, at,
                    DateUtils.FORMAT_SHOW_DATE | DateUtils.FORMAT_SHOW_TIME | DateUtils.FORMAT_ABBREV_MONTH);
            status.setText(getString(R.string.last_checked, time));
        }
    }
}
