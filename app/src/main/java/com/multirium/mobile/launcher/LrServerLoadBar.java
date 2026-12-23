package com.multirium.mobile.launcher;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.util.AttributeSet;
import android.view.View;

/** Rounded track with a clipped fill, matching the reference. */
public final class LrServerLoadBar extends View {
    private final Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF rect=new RectF();
    private int color=0xffffd93a, percent;
    public LrServerLoadBar(Context c, AttributeSet a) { super(c,a); }
    public void setLoad(int value,int fillColor) { percent=Math.max(0,Math.min(100,value)); color=fillColor; invalidate(); }
    @Override protected void onDraw(Canvas c) {
        super.onDraw(c); float w=getWidth(), h=getHeight(); if(w<=0||h<=0)return;
        rect.set(0,0,w,h); paint.setColor(0x66000000); c.drawRoundRect(rect,h/2,h/2,paint);
        if(percent>0){int saved=c.save(); c.clipRect(0,0,w*percent/100f,h); paint.setColor(color); c.drawRoundRect(rect,h/2,h/2,paint); c.restoreToCount(saved);}
    }
}
