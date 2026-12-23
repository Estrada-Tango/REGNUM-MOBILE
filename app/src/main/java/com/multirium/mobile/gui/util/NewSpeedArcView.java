package com.multirium.mobile.gui.util;

import android.content.Context;
import android.graphics.*;
import android.util.AttributeSet;
import android.view.View;

/** LR new dial progress: original 0..450 range, 170 degree sweep and two-degree segments. */
public final class NewSpeedArcView extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF arc = new RectF();
    private int speed;
    private float stroke;
    public NewSpeedArcView(Context c, AttributeSet a) { super(c,a); paint.setStyle(Paint.Style.STROKE); paint.setStrokeCap(Paint.Cap.ROUND); }
    public void setSpeed(int value) { int next = Math.max(0, Math.min(450, value)); if (speed != next) {speed=next; invalidate();} }
    @Override protected void onSizeChanged(int w,int h,int ow,int oh) {
        super.onSizeChanged(w,h,ow,oh);
        float width=Math.min(w,2f*h), height=width/2f, left=(w-width)/2f, top=(h-height)/2f;
        stroke=height*.04f;
        float radius=height-stroke*.5f;
        float cx=left+width/2f,cy=top+height-height*.036f;
        arc.set(cx-radius,cy-radius,cx+radius,cy+radius);
        paint.setShader(new LinearGradient(left,0,left+width,0,new int[]{0xff64e4e6,0xff85f6e8,0xffe6dc79,0xffed5267},new float[]{0f,.45f,.75f,1f},Shader.TileMode.CLAMP));
    }
    @Override protected void onDraw(Canvas c) {
        super.onDraw(c); if(speed==0 || stroke<=0) return;
        float sweep=170f*speed/450f;
        paint.setStrokeWidth(stroke*2.1f);paint.setAlpha(55);c.drawArc(arc,185f,sweep,false,paint);
        paint.setStrokeWidth(stroke);paint.setAlpha(255);
        for(float angle=0;angle<sweep;angle+=2f) c.drawArc(arc,185f+angle,Math.min(1.7f,sweep-angle),false,paint);
    }
}
