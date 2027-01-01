package com.candytek.todoboard;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.util.AttributeSet;
import android.view.View;

/** Shared progress artwork for the workspace header and RemoteViews. */
public final class ProgressArt extends View {
    private final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG);
    private int done, total;
    public ProgressArt(Context context, AttributeSet attrs) { super(context, attrs); }

    void setProgress(int value, int count) {
        done = value;
        total = count;
        invalidate();
    }

    @Override protected void onDraw(Canvas canvas) {
        float h = getHeight(), w = getWidth(), center = w - h * .52f;
        ink.setStyle(Paint.Style.STROKE);
        ink.setStrokeWidth(h * .007f);
        ink.setColor(0x1F9EE7C9);
        for (int n = 0; n < 9; n++) {
            canvas.drawCircle(center + h * .45f, h * 1.27f, h * (.58f + n * .09f), ink);
        }
        ink.setStyle(Paint.Style.FILL);
        ink.setColor(0xFF103E35);
        canvas.drawCircle(center, h * .5f, h * .36f, ink);
        drawRing(canvas, ink, center, h * .5f, h * .30f, done, total, false);
    }

    static Bitmap ring(int size, int done, int total) {
        Bitmap bitmap = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
        drawRing(new Canvas(bitmap), new Paint(Paint.ANTI_ALIAS_FLAG), size * .5f, size * .5f, size * .425f, done, total, true);
        return bitmap;
    }

    private static void drawRing(Canvas canvas, Paint ink, float x, float y, float r, int done, int total, boolean light) {
        ink.setStyle(Paint.Style.STROKE);
        ink.setStrokeWidth(r * .18f);
        ink.setStrokeCap(Paint.Cap.ROUND);
        ink.setColor(light ? 0x2B105945 : 0xFF336257);
        canvas.drawCircle(x, y, r, ink);
        float fraction = total == 0 ? 0 : (float) done / total;
        ink.setColor(light ? 0xFF09684F : 0xFF81EBC1);
        canvas.drawArc(x - r, y - r, x + r, y + r, -90, 360 * fraction, false, ink);
        ink.setStyle(Paint.Style.FILL);
        ink.setTextSize(r * (fraction == 1f ? .46f : .52f));
        ink.setTextAlign(Paint.Align.CENTER);
        ink.setTypeface(Typeface.DEFAULT_BOLD);
        ink.setColor(light ? 0xFF103E35 : 0xFFFFFFFF);
        canvas.drawText(Math.round(fraction * 100) + "%", x, y - (ink.ascent() + ink.descent()) / 2, ink);
    }
}
