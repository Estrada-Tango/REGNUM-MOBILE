package com.multirium.mobile.gui.util;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.util.AttributeSet;
import android.view.View;

/** Reconstructed LR OldProgressPainter: half-circle, 0..450 km/h, original color stops. */
public class OldSpeedArcView extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF arc = new RectF();
    private int speed;
    private static final int[] COLORS = {0xff37d67a, 0xfff2e04b, 0xfff2a34b, 0xffd6455d, 0xffa02035};
    private static final int[] STOPS = {0,100,200,300,450};
    public OldSpeedArcView(Context c, AttributeSet a) { super(c,a); paint.setStyle(Paint.Style.STROKE); paint.setStrokeCap(Paint.Cap.ROUND); }
    public void setSpeed(int value) { int next = Math.max(0, Math.min(450, value)); if (next != speed) { speed = next; invalidate(); } }
    private int color() {
        int i = 0; while (i < 3 && speed >= STOPS[i+1]) i++;
        float f = (speed-STOPS[i])/(float)(STOPS[i+1]-STOPS[i]);
        int a = COLORS[i], b = COLORS[i+1], color = 0xff000000;
        for(int shift=0; shift<=16; shift+=8) color |= Math.round(((a>>shift)&255)*(1-f)+((b>>shift)&255)*f)<<shift;
        return color;
    }
    @Override protected void onDraw(Canvas c) {
        super.onDraw(c);
        if (speed <= 0) return;
        float size = Math.min(getWidth(), getHeight()), stroke = size*.045f, radius = (size-stroke)/2;
        float x=getWidth()/2f, y=getHeight()/2f;
        arc.set(x-radius,y-radius,x+radius,y+radius);
        paint.setStrokeWidth(stroke); paint.setColor(color());
        c.drawArc(arc,180f,180f*speed/450f,false,paint);
    }
}
