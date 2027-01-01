package com.candytek.todoboard;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.inputmethod.InputMethodManager;
import android.widget.FrameLayout;

final class Ui {
    static int dp(android.content.Context c, int value) {
        return Math.round(c.getResources().getDisplayMetrics().density * value);
    }

    static void layout(Activity a, int layout, int maxWidth) {
        a.setContentView(layout);
        FrameLayout parent = a.findViewById(android.R.id.content);
        View child = parent.getChildAt(0);
        if (a.getResources().getConfiguration().screenWidthDp > maxWidth) {
            FrameLayout.LayoutParams params = (FrameLayout.LayoutParams) child.getLayoutParams();
            params.width = dp(a, maxWidth);
            params.gravity = android.view.Gravity.CENTER_HORIZONTAL;
            child.setLayoutParams(params);
        }
        if (Build.VERSION.SDK_INT >= 35) {
            parent.setOnApplyWindowInsetsListener((view, insets) -> {
                android.graphics.Insets edges = insets.getInsets(WindowInsets.Type.systemBars()
                        | WindowInsets.Type.displayCutout() | WindowInsets.Type.ime());
                view.setPadding(edges.left, edges.top, edges.right, edges.bottom);
                return insets;
            });
            parent.requestApplyInsets();
        }
    }

    static void toolbar(Activity a, int layout, int title) {
        layout(a, layout, title == R.string.widget_title ? 980 : 620);
        ((android.widget.TextView) a.findViewById(R.id.title)).setText(title);
        a.findViewById(R.id.back).setOnClickListener(v -> a.finish());
    }

    static void confirm(Activity a, int title, String prompt, Runnable yes) {
        new AlertDialog.Builder(a).setTitle(title).setMessage(prompt).setNegativeButton(R.string.cancel, null)
                .setPositiveButton(title, (d, i) -> yes.run()).show();
    }

    static void keyboard(View input, boolean visible) {
        InputMethodManager ime = input.getContext().getSystemService(InputMethodManager.class);
        if (visible) {
            input.requestFocus();
            input.post(() -> ime.showSoftInput(input, InputMethodManager.SHOW_IMPLICIT));
        } else ime.hideSoftInputFromWindow(input.getWindowToken(), 0);
    }

    static void card(View v, boolean top, boolean bottom) {
        GradientDrawable background = new GradientDrawable();
        background.setColor(v.getContext().getColor(R.color.surface));
        float a = top ? dp(v.getContext(), 18) : 0, b = bottom ? dp(v.getContext(), 18) : 0;
        background.setCornerRadii(new float[] {a,a,a,a,b,b,b,b});
        v.setBackground(background);
    }

    static void chooseSpace(Activity a, Board data, java.util.function.Consumer<String> selected) {
        java.util.List<Board.Row> spaces = data.spaces();
        String[] names = new String[spaces.size()];
        for (int i = 0; i < names.length; i++) names[i] = spaces.get(i).text;
        new AlertDialog.Builder(a).setTitle(R.string.switch_space)
                .setItems(names, (d, i) -> selected.accept(spaces.get(i).id)).show();
    }
}
