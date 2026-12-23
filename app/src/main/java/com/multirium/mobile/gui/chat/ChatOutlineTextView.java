package com.multirium.mobile.gui.chat;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.text.TextPaint;
import android.text.style.ForegroundColorSpan;
import android.util.AttributeSet;
import android.widget.TextView;

/** Two drawing passes: dark outline and original SA-MP colors. No changes to text layout. */
public class ChatOutlineTextView extends TextView {
    private boolean outlineEnabled;
    public ChatOutlineTextView(Context context) { super(context); }
    public ChatOutlineTextView(Context context, AttributeSet attrs) { super(context, attrs); }
    public ChatOutlineTextView(Context context, AttributeSet attrs, int defStyleAttr) { super(context, attrs, defStyleAttr); }
    public void setOutlineEnabled(boolean enabled) {
        if (outlineEnabled != enabled) { outlineEnabled = enabled; invalidate(); }
    }
    public static final class ColorSpan extends ForegroundColorSpan {
        public ColorSpan(int color) { super(color); }
        @Override public void updateDrawState(TextPaint paint) {
            if (paint.getStyle() == Paint.Style.STROKE) paint.setColor(0xF5000000);
            else super.updateDrawState(paint);
        }
    }
    @Override protected void onDraw(Canvas canvas) {
        if (!outlineEnabled || getLayout() == null) { super.onDraw(canvas); return; }
        TextPaint paint = getPaint();
        Paint.Style originalStyle = paint.getStyle();
        Paint.Join originalJoin = paint.getStrokeJoin();
        float originalWidth = paint.getStrokeWidth();
        int originalColor = paint.getColor();
        try {
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeJoin(Paint.Join.ROUND);
            paint.setStrokeWidth(Math.max(1.2f, getTextSize() * .115f));
            paint.setColor(Color.BLACK);
            super.onDraw(canvas);
        } finally {
            paint.setStyle(originalStyle);
            paint.setStrokeJoin(originalJoin);
            paint.setStrokeWidth(originalWidth);
            paint.setColor(originalColor);
        }
        super.onDraw(canvas);
    }
}
