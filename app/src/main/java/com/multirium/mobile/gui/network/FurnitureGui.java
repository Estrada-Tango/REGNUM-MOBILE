package com.multirium.mobile.gui.network;

import android.graphics.*;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import android.widget.FrameLayout;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
import java.util.Random;

/** Four-piece drag puzzle using the original furniture artwork. Server owns completion. */
final class FurnitureGui implements ServerGuiManager.Screen {
    private final Samp activity;
    private final FrameLayout root;
    private final ServerGuiManager manager;
    private Puzzle view;
    private int session;
    private boolean advertised;
    FurnitureGui(Samp activity, FrameLayout root, ServerGuiManager manager) {
        this.activity=activity; this.root=root; this.manager=manager;
    }
    void advertise() {
        if(advertised)return;
        advertised=true;
        try { JSONObject j=new JSONObject();j.put("hello",1);manager.send(71,j); }catch(Exception ignored){}
    }
    public void show(JSONObject data) {
        int token=data.optInt("session"), kind=data.optInt("kind",-1);
        if(token<=0 || kind<0 || kind>2)return;
        hide(); session=token;
        if(activity.mChat!=null)activity.mChat.resetBinder();
        view=new Puzzle(kind,token);
        view.setElevation(110f);
        root.addView(view,new FrameLayout.LayoutParams(-1,-1));
        manager.setModalHud(true);
    }
    private void send(int action,int part) {
        try {JSONObject j=new JSONObject();j.put("session",session);j.put("action",action);if(action==1){j.put("piece",part);j.put("slot",part);}manager.send(71,j);}catch(Exception ignored){}
    }
    private void hide() {
        if(view!=null){root.removeView(view);view=null;manager.setModalHud(false);}
        session=0;
    }
    boolean back(){if(view==null)return false;send(0,-1);hide();return true;}
    public void update(JSONObject j){if(view!=null&&j.optInt("session")==session){view.mask=j.optInt("mask")&15;view.pending=-1;view.invalidate();}}
    public void close(JSONObject j){if(view!=null&&j.optInt("session")==session)hide();}
    public void reset(){hide();advertised=false;}

    private final class Puzzle extends View {
        private final Bitmap bg, furniture, warning;
        private final Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);
        private final Typeface font;
        private final Rect[] src=new Rect[4];
        private final RectF[] target=new RectF[4], home=new RectF[4];
        private final RectF close=new RectF(690,592,846,674);
        private final RectF moving=new RectF();
        private final ColorFilter ghost=new PorterDuffColorFilter(0xffcbd9df,PorterDuff.Mode.SRC_IN);
        private int mask=0, pending=-1, drag=-1, pointer=-1;
        private long pendingAt;
        private float grabX,grabY;
        private boolean closePressed;
        Puzzle(int kind,int seed) {
            super(activity);setClickable(true);setFocusable(true);
            setContentDescription("Соберите мебель, перетаскивая детали. Закрыть.");
            bg=BitmapFactory.decodeResource(getResources(),R.drawable.lr_game_furniture_factory_furniture_factory_bg);
            warning=BitmapFactory.decodeResource(getResources(),R.drawable.lr_game_furniture_factory_warning_icon);
            int[] items={R.drawable.lr_game_furniture_factory_furniture_chair,R.drawable.lr_game_furniture_factory_furniture_closet,R.drawable.lr_game_furniture_factory_furniture_door};
            furniture=BitmapFactory.decodeResource(getResources(),items[kind]);
            font=getResources().getFont(R.font.din_pro_bold);
            float h=310,w=h*furniture.getWidth()/furniture.getHeight(),x=768-w/2,y=181;
            int sw=furniture.getWidth(),sh=furniture.getHeight();
            float[][] pos={{420,105},{1100,145},{360,340},{1190,350}};
            Random random=new Random(seed);
            for(int i=3;i>0;i--){int k=random.nextInt(i+1);float[] a=pos[i];pos[i]=pos[k];pos[k]=a;}
            for(int i=0;i<4;i++){
                int col=i%2,row=i/2;
                src[i]=new Rect(col==0?0:sw/2,row==0?0:sh/2,col==0?sw/2:sw,row==0?sh/2:sh);
                target[i]=new RectF(x+w*src[i].left/sw,y+h*src[i].top/sh,x+w*src[i].right/sw,y+h*src[i].bottom/sh);
                home[i]=new RectF(pos[i][0],pos[i][1],pos[i][0]+target[i].width(),pos[i][1]+target[i].height());
            }
        }
        private void piece(Canvas c,int i,RectF where,boolean silhouette){paint.setColorFilter(silhouette?ghost:null);c.drawBitmap(furniture,src[i],where,paint);paint.setColorFilter(null);}
        protected void onDraw(Canvas c){
            super.onDraw(c);c.save();c.scale(getWidth()/1536f,getHeight()/674f);
            c.drawBitmap(bg,null,new RectF(0,0,1536,674),paint);
            for(int i=0;i<4;i++)piece(c,i,target[i],(mask&(1<<i))==0);
            for(int i=0;i<4;i++)if(i!=drag&&i!=pending&&(mask&(1<<i))==0)piece(c,i,home[i],false);
            if(pending>=0)piece(c,pending,target[pending],false);
            if(drag>=0)piece(c,drag,moving,false);
            paint.setTypeface(font);paint.setTextSize(26);paint.setColor(Color.WHITE);paint.setTextAlign(Paint.Align.LEFT);
            String title="Соберите мебель, перетаскивая детали.";
            float start=(1536-75-paint.measureText(title))/2;
            c.drawBitmap(warning,null,new RectF(start,5,start+61,66),paint);c.drawText(title,start+75,46,paint);
            paint.setColor(closePressed?0xff086582:0xff004b69);c.drawRoundRect(close,9,9,paint);paint.setColor(Color.WHITE);paint.setTextSize(24);paint.setTextAlign(Paint.Align.CENTER);c.drawText("Закрыть",close.centerX(),641,paint);
            c.restore();
        }
        @Override public boolean onTouchEvent(MotionEvent e){
            int a=e.getActionMasked(),idx=e.getActionIndex();
            float x=e.getX(idx)*1536/getWidth(),y=e.getY(idx)*674/getHeight();
            if(a==MotionEvent.ACTION_DOWN){
                pointer=e.getPointerId(idx);closePressed=close.contains(x,y);
                if(closePressed){invalidate();return true;}
                if(pending>=0&&SystemClock.uptimeMillis()-pendingAt>2500)pending=-1;
                if(pending<0){for(int i=3;i>=0;i--)if((mask&(1<<i))==0&&home[i].contains(x,y)){drag=i;moving.set(home[i]);grabX=x-moving.left;grabY=y-moving.top;break;}}
                invalidate();return true;
            }
            if(a==MotionEvent.ACTION_MOVE){int p=e.findPointerIndex(pointer);if(drag>=0&&p>=0){float xx=e.getX(p)*1536/getWidth(),yy=e.getY(p)*674/getHeight();moving.offsetTo(xx-grabX,yy-grabY);invalidate();}return true;}
            if(a==MotionEvent.ACTION_UP||a==MotionEvent.ACTION_POINTER_UP){
                if(e.getPointerId(idx)!=pointer)return true;
                if(closePressed&&close.contains(x,y)){closePressed=false;back();return true;}
                if(drag>=0){int i=drag;moving.offsetTo(x-grabX,y-grabY);float dx=moving.centerX()-target[i].centerX(),dy=moving.centerY()-target[i].centerY();if(dx*dx+dy*dy<=50*50){pending=i;pendingAt=SystemClock.uptimeMillis();send(1,i);}}
                drag=-1;pointer=-1;closePressed=false;invalidate();return true;
            }
            if(a==MotionEvent.ACTION_CANCEL){drag=-1;pointer=-1;closePressed=false;invalidate();}
            return true;
        }
    }
}
