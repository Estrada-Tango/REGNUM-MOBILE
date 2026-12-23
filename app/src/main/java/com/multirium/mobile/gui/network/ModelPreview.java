package com.multirium.mobile.gui.network;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Rect;
import android.graphics.Matrix;
import android.os.Handler;
import android.os.Looper;
import android.util.LruCache;
import android.view.View;
import android.widget.ImageView;
import java.util.ArrayDeque;
import java.util.HashMap;
import java.util.Map;
import android.os.SystemClock;

/** Snapshot of a real streamed game model, not an illustrative image. Main-thread queue. */
public final class ModelPreview {
    private static final Handler ui=new Handler(Looper.getMainLooper());
    private static final LruCache<String,Bitmap> cache=new LruCache<String,Bitmap>(Math.max(8,Math.min(32,(int)(Runtime.getRuntime().maxMemory()/1024/1024/8)))*1024*1024){
        @Override protected int sizeOf(String key,Bitmap value){return value.getAllocationByteCount();}
    };
    private static final Map<String,Long> failed=new HashMap<>();
    private static final Map<String,Integer> attempts=new HashMap<>();
    private static void retryLater(String k){int n=attempts.containsKey(k)?attempts.get(k)+1:1;attempts.put(k,n);failed.put(k,SystemClock.uptimeMillis()+(n>=3?30000:2000));}
    private static final ArrayDeque<Job> jobs=new ArrayDeque<>();
    private static Job active;
    private static int sequence;
    private static boolean available=true;
    private static android.content.SharedPreferences guard;
    private static final java.util.HashSet<Integer> quarantined=new java.util.HashSet<>();
    static void prepare(Context c){initGuard(c);}
    private static void initGuard(Context c){if(guard!=null)return;guard=c.getApplicationContext().getSharedPreferences("axiom_preview_guard_v10848",Context.MODE_PRIVATE);int prev=guard.getInt("pending_vehicle",-1);if(prev>=400&&prev<=611){guard.edit().putBoolean("blocked_"+prev,true).remove("pending_vehicle").apply();}for(int m=400;m<=611;m++)if(guard.getBoolean("blocked_"+m,false))quarantined.add(m);}
    private static void clearGuard(Job j){if(j.kind==1&&guard!=null)guard.edit().remove("pending_vehicle").apply();}
    private static native boolean nativeRequest(int request,int model,int kind,float angle,int size);
    private static final class Job {
        final int model,kind,angle,size; final String key; final int seq;
        Job(int model,int kind,int angle,int size){this.model=model;this.kind=kind;this.angle=angle;this.size=size;key=key(model,kind,angle,size);seq=++sequence;}
    }
    private static String key(int model,int kind,int angle){return key(model,kind,angle,256);}
    private static String key(int model,int kind,int angle,int size){return kind+":"+model+":"+angle+":"+size;}
    static boolean unavailable(int model,int kind,int angle){Integer n=attempts.get(key(model,kind,angle));return !available||(n!=null&&n>=3);}
    static void retry(int model,int kind,int angle){String k=key(model,kind,angle);failed.remove(k);attempts.remove(k);request(model,kind,angle);}
    static Bitmap get(int model,int kind,int angle){return cache.get(key(model,kind,angle));}
    static boolean request(int model,int kind,int angle){return request(model,kind,angle,256);}
    private static boolean request(int model,int kind,int angle,int size){
        if(!available||model<0||(kind==1&&(model<400||model>611||quarantined.contains(model))))return false;
        String k=key(model,kind,angle,size);
        if(cache.get(k)!=null)return false;
        if(attempts.getOrDefault(k,0)>=3)return false;
        Long retry=failed.get(k); if(retry!=null && retry>SystemClock.uptimeMillis())return true;
        failed.remove(k);
        if(active!=null&&active.key.equals(k))return true;
        for(Job j:jobs)if(j.key.equals(k))return true;
        if(jobs.size()>=12)return true;
        jobs.add(new Job(model,kind,angle,size));pump();return available;
    }
    private static void pump(){
        if(active!=null||!available||jobs.isEmpty())return;
        Job j=jobs.remove();active=j;
        if(j.kind==1&&guard!=null)guard.edit().putInt("pending_vehicle",j.model).commit();
        try{
            if(!nativeRequest(j.seq,j.model,j.kind,j.angle,j.size)){clearGuard(j);active=null;retryLater(j.key);ui.postDelayed(ModelPreview::pump,300);return;}
        }catch(UnsatisfiedLinkError error){android.util.Log.e("AXIOMPreview","JNI unavailable",error);clearGuard(j);available=false;active=null;jobs.clear();return;}
        ui.postDelayed(()->{if(active==j){clearGuard(j);retryLater(j.key);active=null;pump();}},8000);
    }
    @SuppressWarnings("unused") public static void onNativeResult(int request,int[] pixels){
        ui.post(()->{if(active==null||active.seq!=request)return;Job j=active;active=null;clearGuard(j);
            if(pixels!=null&&pixels.length==j.size*j.size){Bitmap bitmap=Bitmap.createBitmap(pixels,j.size,j.size,Bitmap.Config.ARGB_8888);cache.put(j.key,bitmap);failed.remove(j.key);attempts.remove(j.key);}else retryLater(j.key);
            pump();});
    }
    static ImageView image(Context c,int model,int kind,int fallback){return new PreviewImage(c,model,kind,fallback,false);}
    static ImageView rotatable(Context c,int model,int kind,int fallback){return new PreviewImage(c,model,kind,fallback,true);}
    /** Detached, centered model. Preserve aspect ratio; no character/background image. */
    static ImageView product(Context c,int model,int kind,int fallback,boolean rotate,boolean hd){
        PreviewImage v=new PreviewImage(c,model,kind,fallback,rotate);
        v.captureSize=hd?512:256;v.productPresentation=true;
        return v;
    }
    /** Auth-only variant: show a loading state instead of a misleading static portrait. */
    public static ImageView authSkin(Context c,int model,boolean rotate){return new PreviewImage(c,model,0,0,rotate,true);}
    /** Auth-only presentation: crop transparent margins and anchor the real model on the podium. */
    public static ImageView authHero(Context c,int model){PreviewImage v=new PreviewImage(c,model,0,0,true,true);v.authPresentation=1;v.setScaleType(ImageView.ScaleType.MATRIX);return v;}
    public static ImageView authHeroHD(Context c,int model){PreviewImage v=new PreviewImage(c,model,0,0,true,true);v.authPresentation=1;v.captureSize=512;v.smoothOrbit=new SkinOrbit();v.setScaleType(ImageView.ScaleType.MATRIX);return v;}
    /** Auth-only presentation: use the upper body of the same captured game model. */
    public static ImageView authThumbnail(Context c,int model){PreviewImage v=new PreviewImage(c,model,0,0,false,true);v.authPresentation=2;return v;}
    private static final class PreviewImage extends ImageView {
        final int model,kind; final boolean authStatus; int angle=35; int captureSize=256; boolean polling; final Rect rect=new Rect(); float downX; Bitmap displayed; int authPresentation; Bitmap presented;
        SkinOrbit smoothOrbit; int shownAngle=35,pendingAngle=Integer.MIN_VALUE,activePointer=-1;
        long lastTick,lastTouch,nextCapture; float lastX;
        int frameSize,frameBottom; float frameWidth,frameHeight;
        boolean wasVisible,productPresentation;
        PreviewImage(Context c,int model,int kind,int fallback,boolean rotate){this(c,model,kind,fallback,rotate,false);}
        PreviewImage(Context c,int model,int kind,int fallback,boolean rotate,boolean authStatus){super(c);initGuard(c);this.model=model;this.kind=kind;this.authStatus=authStatus;if(fallback!=0)setImageResource(fallback);setScaleType(ScaleType.FIT_CENTER);setContentDescription("Превью модели "+model);if(rotate)setOnTouchListener((v,e)->{if(smoothOrbit!=null)return orbitTouch(e);switch(e.getActionMasked()){case android.view.MotionEvent.ACTION_DOWN:downX=e.getX();return true;case android.view.MotionEvent.ACTION_UP:float dx=e.getX()-downX;if(Math.abs(dx)>12){angle=(angle+(dx>0?45:315))%360;request(model,kind,angle,captureSize);}return true;default:return true;}});}
        private final Runnable tick=new Runnable(){public void run(){if(!polling)return;if(smoothOrbit!=null){orbitTick();return;}if(getGlobalVisibleRect(rect)&&rect.width()>0&&rect.height()>0){
            if(captureSize==512&&attempts.getOrDefault(key(model,kind,angle,512),0)>=3)captureSize=256;
            Bitmap b=cache.get(key(model,kind,angle,captureSize));if(b!=null){if(displayed!=b){displayed=b;present(b);}}else {if(!(authStatus&&authPresentation==1&&attempts.getOrDefault(key(model,kind,angle,captureSize),0)>=3))request(model,kind,angle,captureSize);if(getDrawable()==null)invalidate();}}postDelayed(this,450);}};
        private boolean orbitTouch(android.view.MotionEvent e){
            long now=e.getEventTime();
            switch(e.getActionMasked()){
                case android.view.MotionEvent.ACTION_DOWN:
                    activePointer=e.getPointerId(0);lastX=e.getX();lastTouch=now;smoothOrbit.begin(now);return true;
                case android.view.MotionEvent.ACTION_MOVE:
                    int i=e.findPointerIndex(activePointer);if(i<0)return true;
                    float x=e.getX(i);double delta=(x-lastX)*180.0/Math.max(1,getWidth());
                    smoothOrbit.drag(delta,delta*1000/Math.max(1,now-lastTouch),now);lastX=x;lastTouch=now;return true;
                case android.view.MotionEvent.ACTION_POINTER_UP:
                    if(e.getPointerId(e.getActionIndex())==activePointer){smoothOrbit.end(now,true);activePointer=-1;}return true;
                case android.view.MotionEvent.ACTION_UP:
                case android.view.MotionEvent.ACTION_CANCEL:
                    if(activePointer!=-1)smoothOrbit.end(now,e.getActionMasked()==android.view.MotionEvent.ACTION_CANCEL);
                    activePointer=-1;return true;
                default:return true;
            }
        }
        private void orbitTick(){
            long now=SystemClock.uptimeMillis();
            boolean visible=isShown()&&getWindowVisibility()==View.VISIBLE&&hasWindowFocus()&&getGlobalVisibleRect(rect)&&rect.width()>0&&rect.height()>0;
            if(!visible){if(wasVisible){smoothOrbit.suspend(now);activePointer=-1;}wasVisible=false;lastTick=now;postDelayed(tick,450);return;}
            if(!wasVisible){smoothOrbit.suspend(now);lastTick=now;wasVisible=true;}
            smoothOrbit.advance((now-lastTick)/1000.0,now);lastTick=now;
            if(pendingAngle!=Integer.MIN_VALUE){
                String k=key(model,kind,SkinOrbit.wrapped(pendingAngle),captureSize);
                Bitmap b=cache.get(k);
                if(b!=null){shownAngle=pendingAngle;angle=SkinOrbit.wrapped(shownAngle);pendingAngle=Integer.MIN_VALUE;displayed=b;presentOrbit(b);}
                else if(active==null||!active.key.equals(k)){
                    if(captureSize==512&&attempts.getOrDefault(k,0)>=3&&displayed==null){captureSize=256;frameSize=0;}
                    pendingAngle=Integer.MIN_VALUE;nextCapture=Math.max(nextCapture,now+250);
                }
            }
            if(pendingAngle==Integer.MIN_VALUE&&now>=nextCapture&&available){
                int next=displayed==null?shownAngle:smoothOrbit.nextFrame(shownAngle);
                if(displayed==null||next!=shownAngle){
                    int a=SkinOrbit.wrapped(next);String k=key(model,kind,a,captureSize);Bitmap b=cache.get(k);
                    if(b!=null){shownAngle=next;angle=a;displayed=b;presentOrbit(b);nextCapture=now+33;}
                    else if(active==null&&jobs.isEmpty()&&attempts.getOrDefault(k,0)<3&&failed.getOrDefault(k,0L)<=now){
                        angle=a;pendingAngle=next;nextCapture=now+83;
                        if(!request(model,kind,a,captureSize))pendingAngle=Integer.MIN_VALUE;
                    }else if(displayed==null&&captureSize==512&&attempts.getOrDefault(k,0)>=3){captureSize=256;frameSize=0;}
                    else if(displayed!=null&&attempts.getOrDefault(k,0)>=3){
                        // Hold last good image; allow a later retry instead of permanent lock at this angle.
                        if(failed.getOrDefault(k,0L)<=now)attempts.remove(k);
                    }
                }
            }
            if(displayed==null)invalidate();
            postDelayed(tick,33);
        }
        private void presentOrbit(Bitmap b){
            // Fixed framing measured only once. Never resize based on rotation angle.
            if(frameSize!=b.getWidth()){
                int w=b.getWidth(),h=b.getHeight(),l=w,t=h,r=-1,bot=-1;
                int[] pixels=new int[w*h];b.getPixels(pixels,0,w,0,0,w,h);
                for(int y=0;y<h;y++)for(int x=0;x<w;x++)if((pixels[y*w+x]>>>24)>40){l=Math.min(l,x);r=Math.max(r,x);t=Math.min(t,y);bot=Math.max(bot,y);}
                frameSize=w;frameWidth=r>l?Math.max(r-w/2f,w/2f-l)*2+4:w;
                frameHeight=bot>t?bot-t+5:h;frameBottom=bot>t?Math.min(h,bot+3):h;
            }
            presented=b;setImageBitmap(b);alignHero();
        }
        private void present(Bitmap b){
            // Never mutate cached source bitmaps; only auth hero/thumbnails use a crop.
            if(authPresentation==0){
                setImageBitmap(b);
                if(productPresentation){
                    int w=b.getWidth(),h=b.getHeight(),l=w,t=h,r=-1,bot=-1;
                    int[] pixels=new int[w*h];b.getPixels(pixels,0,w,0,0,w,h);
                    for(int y=0;y<h;y++)for(int x=0;x<w;x++)if((pixels[y*w+x]>>>24)>40){l=Math.min(l,x);r=Math.max(r,x);t=Math.min(t,y);bot=Math.max(bot,y);}
                    if(r>l&&bot>t){int margin=Math.max(2,w/32);l=Math.max(0,l-margin);t=Math.max(0,t-margin);r=Math.min(w-1,r+margin);bot=Math.min(h-1,bot+margin);presented=Bitmap.createBitmap(b,l,t,r-l+1,bot-t+1);setImageBitmap(presented);}
                }
                return;
            }
            int w=b.getWidth(),h=b.getHeight(),l=w,t=h,r=-1,bot=-1;
            int[] pixels=new int[w*h];b.getPixels(pixels,0,w,0,0,w,h);
            for(int y=0;y<h;y++)for(int x=0;x<w;x++)if((pixels[y*w+x]>>>24)>40){l=Math.min(l,x);r=Math.max(r,x);t=Math.min(t,y);bot=Math.max(bot,y);}
            if(r>l&&bot>t){
                int height=bot-t+1;
                if(authPresentation==2)bot=Math.min(bot,t+Math.max(1,(int)(height*.52f)));
                l=Math.max(0,l-2);r=Math.min(w-1,r+2);t=Math.max(0,t-2);bot=Math.min(h-1,bot+2);
                presented=Bitmap.createBitmap(b,l,t,r-l+1,bot-t+1);
            }else presented=b;
            setImageBitmap(presented);alignHero();
        }
        private void alignHero(){
            if(authPresentation!=1||presented==null||getWidth()<=0||getHeight()<=0)return;
            if(smoothOrbit!=null&&frameSize>0){
                float scale=Math.min(getWidth()*.92f/frameWidth,getHeight()*.99f/frameHeight);
                Matrix matrix=new Matrix();matrix.setScale(scale,scale);matrix.postTranslate((getWidth()-frameSize*scale)/2f,getHeight()-frameBottom*scale);setImageMatrix(matrix);return;
            }
            float w=getDrawable().getIntrinsicWidth(),h=getDrawable().getIntrinsicHeight();if(w<=0||h<=0)return;
            float scale=Math.min(getWidth()*.92f/w,getHeight()*.99f/h);
            Matrix matrix=new Matrix();matrix.setScale(scale,scale);matrix.postTranslate((getWidth()-w*scale)/2f,getHeight()-h*scale);setImageMatrix(matrix);
        }
        @Override protected void onSizeChanged(int w,int h,int oldw,int oldh){super.onSizeChanged(w,h,oldw,oldh);alignHero();}
        @Override protected void onDraw(android.graphics.Canvas canvas){super.onDraw(canvas);if(getDrawable()!=null)return;android.graphics.Paint paint=new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);paint.setColor(0xffa3c6d9);paint.setTextAlign(android.graphics.Paint.Align.CENTER);paint.setTextSize(Math.max(10,Math.min(getWidth()/13f,getHeight()/6f)));String label=((!available||attempts.getOrDefault(key(model,kind,angle,captureSize),0)>=3)||(kind==1&&(quarantined.contains(model)||model<400||model>611)))?(authStatus?"Нет превью":"Нет превью · ID "+model):(authStatus?"Загрузка…":"Загрузка · ID "+model);canvas.drawText(label,getWidth()/2f,getHeight()/2f,paint);}
        @Override protected void onAttachedToWindow(){super.onAttachedToWindow();polling=true;post(tick);}
        @Override protected void onDetachedFromWindow(){polling=false;removeCallbacks(tick);if(smoothOrbit!=null){smoothOrbit.suspend(SystemClock.uptimeMillis());wasVisible=false;activePointer=-1;}super.onDetachedFromWindow();}
    }
}
