package com.multirium.mobile.gui.network;

import android.content.Context;
import android.graphics.*;
import android.util.AttributeSet;
import android.view.MotionEvent;
import android.view.View;
import com.multirium.mobile.R;

/** Original LR textures, reference layout 1536 x 674. Two independent touch pointers. */
public final class OilGameView extends View {
    interface Listener { void input(int mask); void cancel(); }
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF waterButton = new RectF(158,486,296,624);
    private final RectF oilButton = new RectF(1240,486,1378,624);
    private final RectF closeButton = new RectF(1430,8,1536,101);
    private final Bitmap bg, bar, water, oil, waterBtn, oilBtn, warning;
    private float scale=1, ox, oy, displayWater, displayOil;
    private int targetWater, targetOil, waterPointer=-1, oilPointer=-1;
    private boolean closing;
    private Listener listener;

    public OilGameView(Context c, AttributeSet attrs) {
        super(c,attrs);
        bg=bitmap(R.drawable.lr51_oil_bg); bar=bitmap(R.drawable.lr51_oil_bar);
        water=bitmap(R.drawable.lr51_oil_water); oil=bitmap(R.drawable.lr51_oil_oil);
        waterBtn=bitmap(R.drawable.lr51_oil_waterbtn); oilBtn=bitmap(R.drawable.lr51_oil_oilbtn);
        warning=bitmap(R.drawable.lr51_warning_icon);
        setClickable(true); setFocusable(true); setFocusableInTouchMode(true);
        setContentDescription("Нефтезавод: нажимайте жёлтые кнопки воды и нефти");
    }
    private Bitmap bitmap(int id) { return BitmapFactory.decodeResource(getResources(), id); }
    void setListener(Listener l) { listener=l; }
    int mask() { return (waterPointer>=0?1:0) | (oilPointer>=0?2:0); }
    void progress(int w,int o) { targetWater=Math.max(0,Math.min(100,w)); targetOil=Math.max(0,Math.min(100,o)); invalidate(); }
    void stopInput() { waterPointer=oilPointer=-1; invalidate(); }
    void waiting() { closing=true; stopInput(); invalidate(); }
    void completed() { closing=true; waterPointer=oilPointer=-1; targetWater=targetOil=100; displayWater=displayOil=100; invalidate(); }
    @Override protected void onSizeChanged(int w,int h,int oldw,int oldh) {
        scale=Math.max(.001f,Math.min(w/1536f,h/674f)); ox=(w-1536*scale)/2; oy=(h-674*scale)/2;
        stopInput();
    }
    private void drawBitmap(Canvas c,Bitmap b,float l,float t,float r,float bottom) {
        p.setColor(Color.WHITE); p.setShader(null); c.drawBitmap(b,null,new RectF(l,t,r,bottom),p);
    }
    private void text(Canvas c,String s,float x,float y,float size) {
        p.setShader(null); p.setColor(Color.WHITE); p.setTypeface(Typeface.create("sans-serif-condensed",Typeface.BOLD));
        p.setTextSize(size); p.setTextAlign(Paint.Align.CENTER); c.drawText(s,x,y,p);
    }
    @Override protected void onDraw(Canvas c) {
        super.onDraw(c);
        drawBitmap(c,bg,0,0,getWidth(),getHeight());
        c.save(); c.translate(ox,oy); c.scale(scale,scale);
        drawBitmap(c,warning,480,28,523,71);
        text(c,"Нажимайте кнопки воды и нефти",794,44,23);
        text(c,"Каждое нажатие добавляет 20–40%",794,71,23);
        displayWater=animate(displayWater,targetWater); displayOil=animate(displayOil,targetOil);
        tube(c,498,displayWater,true); tube(c,1038,displayOil,false);
        drawBitmap(c,water,480,102,516,139); drawBitmap(c,oil,1021,102,1055,136);
        button(c,waterBtn,waterButton,waterPointer>=0); button(c,oilBtn,oilButton,oilPointer>=0);
        p.setColor(Color.WHITE); p.setStrokeWidth(15); p.setStrokeCap(Paint.Cap.ROUND);
        c.drawLine(1460,32,1503,76,p); c.drawLine(1503,32,1460,76,p);
        if(closing && (targetWater<100 || targetOil<100)) text(c,"Ожидание сервера…",768,640,24);
        c.restore();
        if(Math.abs(displayWater-targetWater)>.1f || Math.abs(displayOil-targetOil)>.1f) postInvalidateOnAnimation();
    }
    private float animate(float a,float b) { return Math.abs(a-b)<.15f?b:a+(b-a)*.30f; }
    private void tube(Canvas c,float x,float value,boolean blue) {
        drawBitmap(c,bar,x-43,143,x+43,582);
        float left=x-32,right=x+32,top=177,bottom=580;
        RectF inside=new RectF(left,top,right,bottom);
        Path clip=new Path(); clip.addRoundRect(inside,new float[]{0,0,0,0,32,32,32,32},Path.Direction.CW);
        c.save(); c.clipPath(clip);
        float y=bottom-(bottom-top)*value/100f;
        if(blue) p.setShader(new LinearGradient(0,top,0,bottom,0xff08618e,0xff25b7db,Shader.TileMode.CLAMP));
        else { p.setShader(null); p.setColor(0xff202629); }
        c.drawRect(left,y,right,bottom,p); p.setShader(null); c.restore();
        p.setColor(0xffc7dce0); p.setStrokeWidth(3.5f); p.setStrokeCap(Paint.Cap.BUTT); c.drawLine(x-43,177,x+43,177,p);
        text(c,Math.round(value)+"%",x,612,30);
    }
    private void button(Canvas c,Bitmap b,RectF rect,boolean down) {
        c.save(); if(down) c.scale(.91f,.91f,rect.centerX(),rect.centerY());
        drawBitmap(c,b,rect.left,rect.top,rect.right,rect.bottom); c.restore();
    }
    private boolean hit(RectF r,MotionEvent e,int i) {return r.contains((e.getX(i)-ox)/scale,(e.getY(i)-oy)/scale);}
    @Override public boolean onTouchEvent(MotionEvent e) {
        int a=e.getActionMasked(),i=e.getActionIndex();
        int id=e.getPointerCount()>i?e.getPointerId(i):-1;
        if(closing) return true;
        if(a==MotionEvent.ACTION_DOWN && getParent()!=null) getParent().requestDisallowInterceptTouchEvent(true);
        if(a==MotionEvent.ACTION_DOWN || a==MotionEvent.ACTION_POINTER_DOWN) {
            if(hit(closeButton,e,i)) {waiting(); if(listener!=null)listener.cancel(); return true;}
            if(waterPointer<0 && hit(waterButton,e,i)) {waterPointer=id;if(targetWater<100&&listener!=null)listener.input(1);}
            else if(oilPointer<0 && hit(oilButton,e,i)) {oilPointer=id;if(targetOil<100&&listener!=null)listener.input(2);}
        } else if(a==MotionEvent.ACTION_MOVE) {
            int wi=waterPointer<0?-1:e.findPointerIndex(waterPointer);
            int oi=oilPointer<0?-1:e.findPointerIndex(oilPointer);
            if(wi<0 || !hit(waterButton,e,wi))waterPointer=-1;
            if(oi<0 || !hit(oilButton,e,oi))oilPointer=-1;
        } else if(a==MotionEvent.ACTION_UP || a==MotionEvent.ACTION_POINTER_UP) {
            if(id==waterPointer)waterPointer=-1;if(id==oilPointer)oilPointer=-1;
            if(a==MotionEvent.ACTION_UP) { waterPointer=oilPointer=-1; if(getParent()!=null)getParent().requestDisallowInterceptTouchEvent(false); }
        } else if(a==MotionEvent.ACTION_CANCEL) {waterPointer=oilPointer=-1;}
        invalidate(); return true;
    }
    @Override public void onWindowFocusChanged(boolean focus) { super.onWindowFocusChanged(focus); if(!focus)stopInput(); }
}
