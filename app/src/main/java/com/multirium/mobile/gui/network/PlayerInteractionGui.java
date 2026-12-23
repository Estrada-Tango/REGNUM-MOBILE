package com.multirium.mobile.gui.network;

import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.ViewConfiguration;
import android.util.Log;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.ImageView;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONArray;
import org.json.JSONObject;
import java.util.HashMap;
import java.util.HashSet;

/** GUI 72. Native projection updates only supply positions; the server controls all actions. */
final class PlayerInteractionGui implements ServerGuiManager.Screen {
    private static final String[] LABELS={"Показать\nвоенный\nбилет","Показать\nмедкарту","Показать\nПТС","Показать\nпаспорт","Пожать\nруку","Показать\nлицензии","Добавить\nв игнор","Закрыть"};
    private static final int[] ASSETS={R.drawable.lr_game_interaction_interaction_militaryid_btn,R.drawable.lr_game_interaction_interaction_medcard_btn,R.drawable.lr_game_interaction_interaction_pts_btn,R.drawable.lr_game_interaction_interaction_passport_btn,R.drawable.lr_game_interaction_interaction_handshake_btn,R.drawable.lr_game_interaction_interaction_showlic_btn,R.drawable.lr_game_interaction_interaction_ignore_btn,R.drawable.lr_game_interaction_interaction_item_close};
    private static final int[][] POS={{119,108,146,147},{23,264,146,147},{214,264,146,147},{119,420,146,147},{1271,108,146,147},{1175,264,146,147},{1367,264,146,147},{1271,412,146,163}};
    private final Samp activity; private final FrameLayout root; private final ServerGuiManager manager;
    private final FrameLayout markers; private final HashMap<Integer,View> markerViews=new HashMap<>();
    private final Handler handler=new Handler(Looper.getMainLooper());
    private Stage menu; private FrameLayout offer; private int menuToken,offerToken; private boolean ready,blocked; private long lastTap,lastProjection,lastHello;
    private int pendingTarget=-1;
    private final Runnable requestTimeout=this::onRequestTimeout;
    private void onRequestTimeout(){if(pendingTarget>=0){Log.w("AXIOMInteraction","No GUI 72 response for target "+pendingTarget);pendingTarget=-1;manager.notifyLocal("Игрок недоступен. Подойдите ближе и попробуйте снова.",2);}}
    PlayerInteractionGui(Samp a,FrameLayout r,ServerGuiManager m){activity=a;root=r;manager=m;markers=new FrameLayout(a);markers.setClickable(false);markers.setClipChildren(false);root.addView(markers,new FrameLayout.LayoutParams(-1,-1));}
    void advertise(){long now=SystemClock.uptimeMillis();if(ready||(lastHello!=0&&now-lastHello<2000))return;lastHello=now;try{JSONObject j=new JSONObject();j.put("hello",1);manager.send(72,j);}catch(Exception e){Log.w("AXIOMInteraction","Handshake failed",e);}}
    void block(boolean b){blocked=b;if(b){clearMarkers();cancelRequest();}}
    private void cancelRequest(){pendingTarget=-1;handler.removeCallbacks(requestTimeout);}
    private void clearMarkers(){markers.removeAllViews();markerViews.clear();}
    private final Runnable stale=()->{if(SystemClock.uptimeMillis()-lastProjection>=350)clearMarkers();};
    void project(JSONObject d){lastProjection=SystemClock.uptimeMillis();handler.removeCallbacks(stale);handler.postDelayed(stale,360);if(!ready&&!blocked&&d.optJSONArray("points")!=null&&d.optJSONArray("points").length()>0)advertise();if(!ready||blocked||menu!=null||offer!=null||root.getWidth()==0||root.getHeight()==0){clearMarkers();return;}JSONArray pts=d.optJSONArray("points");if(pts==null){clearMarkers();return;}HashSet<Integer> visible=new HashSet<>();int size=Math.max(26,Math.round(root.getHeight()*0.055f));
        for(int i=0;i<Math.min(12,pts.length());i++){JSONArray p=pts.optJSONArray(i);if(p==null||p.length()!=3)continue;int id=p.optInt(0,-1);double x=p.optDouble(1,-1),y=p.optDouble(2,-1);if(id<0||id>=1000||!Double.isFinite(x)||!Double.isFinite(y)||x<=0||x>=1||y<=0||y>=1)continue;visible.add(id);View v=markerViews.get(id);if(v==null){v=new HandButton(id);v.setContentDescription("Взаимодействовать с игроком "+id);v.setOnClickListener(w->request(id));markers.addView(v,new FrameLayout.LayoutParams(size,size));markerViews.put(id,v);}FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)v.getLayoutParams();if(lp.width!=size||lp.height!=size){lp.width=size;lp.height=size;v.setLayoutParams(lp);}v.setTranslationX((float)(x*root.getWidth()-size/2f));v.setTranslationY((float)(y*root.getHeight()-size/2f));}
        for(Integer id:new HashSet<>(markerViews.keySet()))if(!visible.contains(id)){markers.removeView(markerViews.remove(id));}
    }
    private void request(int id){
        long now=SystemClock.uptimeMillis();
        if(!ready||blocked||menu!=null||offer!=null||pendingTarget>=0||!markerViews.containsKey(id)||now-lastProjection>350||now-lastTap<600)return;
        lastTap=now;pendingTarget=id;
        try{JSONObject j=new JSONObject();j.put("op",1);j.put("target",id);manager.send(72,j);Log.d("AXIOMInteraction","Requested GUI 72 for target "+id);handler.postDelayed(requestTimeout,3000);}
        catch(Exception e){cancelRequest();Log.w("AXIOMInteraction","Request failed",e);}
    }
    private void send(int op,int session,int action){if(session<=0)return;try{JSONObject j=new JSONObject();j.put("op",op);j.put("session",session);if(action>=0)j.put("action",action);manager.send(72,j);}catch(Exception ignored){}}
    @Override public void show(JSONObject d){int token=d.optInt("session"),mode=d.optInt("mode");if(token<=0)return;if(mode==1){cancelRequest();showMenu(d,token);}else if(mode==2){cancelRequest();showOffer(d,token);}}
    private TextView text(String value,int color){TextView v=new TextView(activity);v.setText(value);v.setTextColor(color);v.setGravity(Gravity.CENTER);v.setIncludeFontPadding(false);v.setTypeface(activity.getResources().getFont(R.font.roboto_regular));return v;}
    private void showMenu(JSONObject data,int token){hideMenu();hideOffer();if(activity.mChat!=null)activity.mChat.resetBinder();menuToken=token;clearMarkers();menu=new Stage();menu.setBackgroundColor(0x66000000);menu.setClickable(true);menu.setElevation(95f);
        for(int i=0;i<POS.length;i++){final int index=i;FrameLayout item=new FrameLayout(activity);ImageView img=new ImageView(activity);img.setImageResource(ASSETS[i]);img.setScaleType(ImageView.ScaleType.FIT_CENTER);item.addView(img,new FrameLayout.LayoutParams(-1,-1));TextView t=text(LABELS[i],Color.WHITE);FrameLayout.LayoutParams textParams=new FrameLayout.LayoutParams(-1,-1);textParams.topMargin=0;item.addView(t,textParams);menu.sizes.put(t,20);menu.buttonLabels.put(t,i);int[] p=POS[i];menu.place(item,p[0],p[1],p[2],p[3]);item.setContentDescription(LABELS[i].replace('\n',' '));item.setOnClickListener(v->{int session=menuToken;hideMenu();send(index==7?3:2,session,index==7?-1:index);});}
        TextView heading=text("Взаимодействие с",Color.WHITE);menu.placeText(heading,500,512,536,37,25);FrameLayout nameBox=new FrameLayout(activity);ImageView bg=new ImageView(activity);bg.setImageResource(R.drawable.lr_game_interaction_ineteraction_button);bg.setScaleType(ImageView.ScaleType.FIT_XY);nameBox.addView(bg,new FrameLayout.LayoutParams(-1,-1));TextView name=text(data.optString("name")+"["+data.optInt("target")+"]",0xff171717);name.setSingleLine(true);nameBox.addView(name,new FrameLayout.LayoutParams(-1,-1));menu.sizes.put(name,23);menu.place(nameBox,630,549,276,65);
        root.addView(menu,new FrameLayout.LayoutParams(-1,-1));manager.setModalHud(true);
    }
    private GradientDrawable background(int color,int radius){GradientDrawable b=new GradientDrawable();b.setColor(color);b.setCornerRadius(radius*activity.getResources().getDisplayMetrics().density);return b;}
    private void showOffer(JSONObject d,int token){if(menu!=null){int old=menuToken;hideMenu();send(3,old,-1);}hideOffer();clearMarkers();offerToken=token;int width=Math.max(220,Math.round(root.getWidth()*.30f));int padding=Math.max(8,Math.round(root.getHeight()*.015f));offer=new FrameLayout(activity);offer.setElevation(110f);offer.setBackground(background(0xeb152c35,9));offer.setPadding(padding,padding,padding,padding);offer.setClickable(true);LinearLayout content=new LinearLayout(activity);content.setOrientation(LinearLayout.VERTICAL);offer.addView(content,new FrameLayout.LayoutParams(-1,-2));TextView title=text("Взаимодействие",0xff36c3df);title.setTypeface(activity.getResources().getFont(R.font.din_pro_bold));title.setTextSize(TypedValue.COMPLEX_UNIT_PX,root.getHeight()*.035f);content.addView(title,new LinearLayout.LayoutParams(-1,-2));TextView msg=text(d.optString("name")+"\n"+d.optString("actionText"),Color.WHITE);msg.setTextSize(TypedValue.COMPLEX_UNIT_PX,root.getHeight()*.031f);msg.setPadding(0,padding,0,padding);content.addView(msg,new LinearLayout.LayoutParams(-1,-2));LinearLayout row=new LinearLayout(activity);row.setOrientation(LinearLayout.HORIZONTAL);content.addView(row,new LinearLayout.LayoutParams(-1,-2));for(int i=0;i<2;i++){final boolean accept=i==0;TextView b=text(accept?"Принять":"Отклонить",accept?0xff152028:Color.WHITE);b.setTextSize(TypedValue.COMPLEX_UNIT_PX,root.getHeight()*.029f);b.setBackground(background(accept?0xffffc800:0xff24617a,6));LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(0,Math.max(32,(int)(root.getHeight()*.073f)),1f);lp.setMargins(i==0?0:padding/2,0,0,0);row.addView(b,lp);b.setOnClickListener(v->{int session=offerToken;hideOffer();send(accept?4:5,session,-1);});}FrameLayout.LayoutParams pos=new FrameLayout.LayoutParams(width,-2,Gravity.TOP|Gravity.RIGHT);pos.topMargin=Math.round(root.getHeight()*.30f);pos.rightMargin=padding;root.addView(offer,pos);handler.postDelayed(()->{if(offerToken==token){hideOffer();send(5,token,-1);}},Math.max(1,Math.min(20,d.optInt("seconds",20)))*1000L);}
    private void hideMenu(){if(menu!=null){root.removeView(menu);menu=null;manager.setModalHud(false);}menuToken=0;}
    private void hideOffer(){if(offer!=null){root.removeView(offer);offer=null;}offerToken=0;}
    boolean back(){if(menu!=null){int t=menuToken;hideMenu();send(3,t,-1);return true;}if(offer!=null){int t=offerToken;hideOffer();send(5,t,-1);return true;}return false;}
    public void update(JSONObject d){if(d.optInt("ready")==1)ready=true;}
    public void close(JSONObject d){int token=d.optInt("session");if(token==menuToken)hideMenu();if(token==offerToken)hideOffer();}
    public void reset(){hideMenu();hideOffer();clearMarkers();ready=blocked=false;lastHello=lastTap=lastProjection=0;cancelRequest();handler.removeCallbacks(stale);}
    private final class HandButton extends View {
        final Paint p=new Paint(3);
        private final int targetId;
        private final float slop;
        private int pointer=-1;
        private float startX,startY;
        private boolean moved;
        HandButton(int targetId){super(activity);this.targetId=targetId;setClickable(true);slop=ViewConfiguration.get(activity).getScaledTouchSlop()*1.5f;}
        // Use screen coordinates so the moving marker does not cancel a stationary tap.
        @Override public boolean onTouchEvent(MotionEvent e){
            switch(e.getActionMasked()){
                case MotionEvent.ACTION_DOWN:
                    pointer=e.getPointerId(0);startX=e.getRawX();startY=e.getRawY();moved=false;
                    getParent().requestDisallowInterceptTouchEvent(true);setPressed(true);return true;
                case MotionEvent.ACTION_MOVE:
                    if(e.getPointerCount()!=1||e.findPointerIndex(pointer)!=0||Math.hypot(e.getRawX()-startX,e.getRawY()-startY)>slop)moved=true;
                    return true;
                case MotionEvent.ACTION_POINTER_DOWN: moved=true;return true;
                case MotionEvent.ACTION_UP:
                    boolean tap=pointer==e.getPointerId(0)&&!moved&&Math.hypot(e.getRawX()-startX,e.getRawY()-startY)<=slop;
                    finishTouch();if(tap&&markerViews.get(targetId)==this)performClick();return true;
                case MotionEvent.ACTION_CANCEL: finishTouch();return true;
                default:return true;
            }
        }
        private void finishTouch(){pointer=-1;setPressed(false);if(getParent()!=null)getParent().requestDisallowInterceptTouchEvent(false);}
        @Override protected void onDetachedFromWindow(){finishTouch();super.onDetachedFromWindow();}
        @Override public boolean performClick(){return super.performClick();}
        protected void onDraw(Canvas c){
            c.save();c.scale(getWidth()/48f,getHeight()/48f);
            p.setStyle(Paint.Style.FILL);p.setColor(0x55212a36);c.drawCircle(24,24,23,p);
            p.setColor(0x999ba6b7);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(1.7f);p.setStrokeCap(Paint.Cap.ROUND);
            c.drawArc(13,7,30,24,155,235,false,p);
            p.setStyle(Paint.Style.FILL);Path h=new Path();h.moveTo(20,36);h.cubicTo(16,31,12,25,15,23);h.cubicTo(17,21,19,25,21,27);h.lineTo(21,15);h.cubicTo(21,10,26,10,26,15);h.lineTo(26,22);h.cubicTo(28,20,31,22,32,24);h.cubicTo(36,23,38,27,36,31);h.lineTo(33,39);h.lineTo(22,39);h.close();c.drawPath(h,p);c.restore();
        }
    }
    private final class Stage extends ViewGroup{final java.util.ArrayList<int[]> bounds=new java.util.ArrayList<>();final HashMap<TextView,Integer> sizes=new HashMap<>(),buttonLabels=new HashMap<>();float sx,sy;Stage(){super(activity);}void place(View v,int x,int y,int w,int h){bounds.add(new int[]{x,y,w,h});addView(v);}void placeText(TextView t,int x,int y,int w,int h,int size){sizes.put(t,size);place(t,x,y,w,h);}protected void onMeasure(int ws,int hs){int w=MeasureSpec.getSize(ws),h=MeasureSpec.getSize(hs);setMeasuredDimension(w,h);sx=w/1536f;sy=h/674f;float scale=Math.min(sx,sy);for(java.util.Map.Entry<TextView,Integer> e:sizes.entrySet()){TextView v=e.getKey();v.setTextSize(TypedValue.COMPLEX_UNIT_PX,e.getValue()*scale);Integer i=buttonLabels.get(v);if(i!=null)v.setPadding(0,i==7?0:Math.round(35*sy),0,0);}for(int i=0;i<getChildCount();i++){int[] b=bounds.get(i);getChildAt(i).measure(MeasureSpec.makeMeasureSpec(Math.round(b[2]*sx),MeasureSpec.EXACTLY),MeasureSpec.makeMeasureSpec(Math.round(b[3]*sy),MeasureSpec.EXACTLY));}}protected void onLayout(boolean c,int l,int t,int r,int b){for(int i=0;i<getChildCount();i++){int[] p=bounds.get(i);View v=getChildAt(i);int x=Math.round(p[0]*sx),y=Math.round(p[1]*sy);v.layout(x,y,x+v.getMeasuredWidth(),y+v.getMeasuredHeight());}}}
}
