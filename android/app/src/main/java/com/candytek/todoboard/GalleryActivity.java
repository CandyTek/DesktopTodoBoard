package com.candytek.todoboard;

import android.app.Activity;
import android.app.AlertDialog;
import android.appwidget.AppWidgetManager;
import android.content.ComponentName;
import android.content.Context;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;
import android.widget.ArrayAdapter;
import android.widget.Spinner;
import android.widget.Switch;

import java.util.List;

public final class GalleryActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        Ui.toolbar(this, R.layout.gallery, R.string.widget_title);
    }

    static Board example(Context context) {
        Board example = new Board();
        String space = example.add("-", context.getString(R.string.example_space), 0).id;
        example.add(space, context.getString(R.string.example_task_a), Board.PIN);
        example.add(space, context.getString(R.string.example_task_b), 0);
        example.add(space, context.getString(R.string.example_task_c), Board.LATER);
        example.add(space, "1", Board.DONE);
        example.add(space, "2", Board.DONE);
        return example;
    }

    @Override protected void onResume() {
        super.onResume();
        LinearLayout previews = findViewById(R.id.previews);
        previews.removeViews(1, previews.getChildCount() - 1);
        Board example = example(this);
        String space = example.spaces().get(0).id;
        boolean wide = getResources().getConfiguration().screenWidthDp >= 800;
        LinearLayout row = null;
        for (Widgets.Kind kind : Widgets.Kind.values()) {
            View item = getLayoutInflater().inflate(R.layout.gallery_item, previews, false);
            ((TextView) item.findViewById(R.id.label)).setText(kind.label);
            ((TextView) item.findViewById(R.id.detail)).setText(kind.detail);
            FrameLayout sample = item.findViewById(R.id.sample);
            View view = Widgets.build(this, kind, 0, example, space, true).apply(this, sample);
            int width = kind == Widgets.Kind.PROGRESS ? Ui.dp(this, 156) : -1;
            sample.addView(view, new FrameLayout.LayoutParams(width, Ui.dp(this, kind.height), Gravity.CENTER));
            item.findViewById(R.id.pin_widget).setOnClickListener(v -> pin(kind));
            int[] installed = AppWidgetManager.getInstance(this).getAppWidgetIds(new ComponentName(this, kind.provider));
            View options = item.findViewById(R.id.widget_options);
            options.setVisibility(installed.length == 0 ? View.GONE : View.VISIBLE);
            options.setOnClickListener(v -> configure(kind, installed));
            if (wide) {
                if (row == null || row.getChildCount() == 2) {
                    row = new LinearLayout(this);
                    previews.addView(row, new LinearLayout.LayoutParams(-1, -2));
                }
                LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(0, -2, 1);
                params.setMarginStart(Ui.dp(this, 10));
                params.setMarginEnd(Ui.dp(this, 10));
                row.addView(item, params);
            } else previews.addView(item);
        }
    }

    private void configure(Widgets.Kind kind, int[] ids) {
        if (ids.length == 1) { customize(kind, ids[0]); return; }
        Repository repo = Repository.get(this);
        String[] choices = new String[ids.length];
        for (int i = 0; i < ids.length; i++) {
            String name = repo.board().rows.get(Widgets.space(repo, ids[i])).text;
            choices[i] = getString(R.string.widget_instance, name, ids[i]);
        }
        new AlertDialog.Builder(this).setTitle(R.string.widget_choose)
                .setItems(choices, (d, which) -> customize(kind, ids[which])).show();
    }

    private void customize(Widgets.Kind kind, int id) {
        Repository repo = Repository.get(this);
        View view = getLayoutInflater().inflate(R.layout.widget_options, null);
        Switch glass = view.findViewById(R.id.translucent);
        Switch feature = view.findViewById(R.id.feature);
        glass.setChecked(repo.prefs.getBoolean("glass" + id, false));
        feature.setChecked(repo.prefs.getBoolean("feature" + id, false));
        switch (kind) {
            case LIST: feature.setText(R.string.widget_hide_done); break;
            case FOCUS: feature.setText(R.string.widget_pinned); break;
            case PROGRESS: feature.setText(R.string.widget_all); break;
            case CAPTURE: feature.setVisibility(View.GONE); break;
        }
        List<Board.Row> spaces = repo.board().spaces();
        String[] names = new String[spaces.size() + 1];
        names[0] = getString(R.string.widget_auto_space);
        String current = repo.prefs.getString("space" + id, "");
        int selected = 0;
        for (int i = 0; i < spaces.size(); ++i) {
            names[i + 1] = spaces.get(i).text;
            if (current.equals(spaces.get(i).id)) selected = i + 1;
        }
        Spinner spinner = view.findViewById(R.id.pick_space);
        ArrayAdapter<String> adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, names);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        spinner.setAdapter(adapter);
        spinner.setSelection(selected);
        if (kind == Widgets.Kind.PROGRESS) {
            spinner.setEnabled(!feature.isChecked());
            feature.setOnCheckedChangeListener((button, checked) -> spinner.setEnabled(!checked));
        }
        new AlertDialog.Builder(this).setTitle(kind.label).setView(view).setNegativeButton(R.string.cancel, null)
                .setPositiveButton(R.string.save, (d, n) -> {
                    int choice = spinner.getSelectedItemPosition();
                    repo.prefs.edit().putString("space" + id, choice <= 0 ? "" : spaces.get(choice - 1).id)
                            .putBoolean("glass" + id, glass.isChecked()).putBoolean("feature" + id, feature.isChecked())
                            .remove("focus" + id).apply();
                    Widgets.refresh(this);
                }).show();
    }

    private void pin(Widgets.Kind kind) {
        AppWidgetManager manager = AppWidgetManager.getInstance(this);
        if (!manager.isRequestPinAppWidgetSupported() ||
                !manager.requestPinAppWidget(new ComponentName(this, kind.provider), null, null)) {
            Toast.makeText(this, R.string.widget_manual, Toast.LENGTH_LONG).show();
        }
    }
}
