package com.multirium.mobile.gui.hud;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.util.AttributeSet;
import androidx.appcompat.widget.AppCompatTextView;

public class OutlinedDebugTextView extends AppCompatTextView {
    private final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    public OutlinedDebugTextView(Context c) { super(c); }
    public OutlinedDebugTextView(Context c, AttributeSet a) { super(c, a); }
    public OutlinedDebugTextView(Context c, AttributeSet a, int s) { super(c, a, s); }
    @Override protected void onDraw(Canvas canvas) {
        String[] rows = getText().toString().split("\n", -1);
        if (rows.length == 0 || getWidth() <= 0 || getHeight() <= 0) return;
        ink.setTypeface(getTypeface());
        float size = Math.max(1f, getHeight() / (rows.length * 1.18f));
        ink.setTextSize(size);
        float longest = 0f;
        for (String row : rows) longest = Math.max(longest, ink.measureText(row));
        if (longest > getWidth() - 6f) ink.setTextSize(Math.max(1f, size * (getWidth() - 6f) / longest));
        float lineHeight = ink.getTextSize() * 1.12f;
        float y = Math.max(-ink.getFontMetrics().ascent + 2f, getHeight() - (rows.length - 1) * lineHeight - ink.getFontMetrics().descent - 2f);
        float x = 3f;
        ink.setStrokeJoin(Paint.Join.ROUND);
        for (String row : rows) {
            ink.setStyle(Paint.Style.STROKE); ink.setStrokeWidth(Math.max(1f, ink.getTextSize() * .095f)); ink.setColor(Color.BLACK);
            canvas.drawText(row, x, y, ink);
            ink.setStyle(Paint.Style.FILL); ink.setColor(Color.WHITE);
            canvas.drawText(row, x, y, ink);
            y += lineHeight;
        }
    }
}
