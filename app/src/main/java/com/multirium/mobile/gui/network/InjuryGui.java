package com.multirium.mobile.gui.network;

import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.text.SpannableString;
import android.text.Spanned;
import android.text.style.ForegroundColorSpan;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.LinearInterpolator;
import android.view.animation.RotateAnimation;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.TextView;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
import java.util.ArrayList;
import java.util.HashMap;

/** Server-authorized injury screen, with a monotonic countdown (server verifies eligibility). */
final class InjuryGui implements ServerGuiManager.Screen {
    private final Samp activity; private final FrameLayout root; private final ServerGuiManager manager;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private Stage stage; private ImageView rays; private TextView hospital,help,helpInfo; private int session; private long unlockAt; private boolean advertised,waiting;
    private final Runnable tick=new Runnable(){public void run(){if(stage==null)return;long left=Math.max(0,(unlockAt-SystemClock.elapsedRealtime()+999)/1000);hospital.setText(waiting?"Отправка…":left>0?"Доступно через "+left:"В больницу");hospital.setBackground(bg(left>0||waiting?0xffbfbfbf:0xffffc400));hospital.setTextColor(left>0||waiting?Color.WHITE:0xff202020);hospital.setEnabled(left==0&&!waiting);handler.postDelayed(this,200);}};
    InjuryGui(Samp a,FrameLayout r,ServerGuiManager m){activity=a;root=r;manager=m;}
    void advertise(){if(advertised)return;advertised=true;try{JSONObject j=new JSONObject();j.put("hello",1);manager.send(74,j);}catch(Exception ignored){}}
    boolean back(){return stage!=null;}
    boolean active(){return stage!=null;}
    public void show(JSONObject j){int id=j.optInt("session");if(id<=0)return;hide();session=id;unlockAt=SystemClock.elapsedRealtime()+Math.max(0,Math.min(15,j.optInt("seconds",15)))*1000L;waiting=false;stage=new Stage();stage.setBackgroundColor(0xe5111212);stage.setClickable(true);stage.setElevation(130f);
        rays=image(R.drawable.lr_game_pre_death_pre_death_smile_background);rays.setAlpha(.50f);stage.place(rays,444,-150,712,712,0);RotateAnimation spin=new RotateAnimation(0,360,1,.5f,1,.5f);spin.setDuration(30000);spin.setInterpolator(new LinearInterpolator());spin.setRepeatCount(-1);rays.startAnimation(spin);
        ImageView smile=image(R.drawable.lr_game_pre_death_pre_death_smile);stage.place(smile,685,93,230,238,0);
        TextView title=label("Вы были ранены");SpannableString span=new SpannableString("Вы были ранены");span.setSpan(new ForegroundColorSpan(0xffffc400),8,span.length(),Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);title.setText(span);stage.place(title,250,367,1100,49,34);
        String killer=j.optString("killer","");int killerId=j.optInt("killerId",-1);if(killerId>=0&&!killer.isEmpty()){TextView k=label("Вас убил: "+killer+" ["+killerId+"]");stage.place(k,230,420,1140,35,22);}
        help=label("Ждать помощи");help.setBackground(bg(0xff165975));stage.place(help,256,467,400,71,26);help.setOnClickListener(v->{help.setEnabled(false);send(0);});
        hospital=label("");stage.place(hospital,944,467,400,71,26);hospital.setOnClickListener(v->{if(SystemClock.elapsedRealtime()<unlockAt||waiting)return;waiting=true;send(1);handler.postDelayed(()->{if(stage!=null&&session==id)waiting=false;},2500);});
        helpInfo=label("*вызов врача скорой помощи");stage.place(helpInfo,225,549,462,64,18);
        TextView note=label("*отправляет Вас в больницу —\nдоступно через 15 секунд");stage.place(note,913,549,462,64,18);
        root.addView(stage,new FrameLayout.LayoutParams(-1,-1));manager.setModalHud(true);handler.post(tick);
    }
    private void send(int action){try{JSONObject j=new JSONObject();j.put("session",session);j.put("action",action);manager.send(74,j);}catch(Exception ignored){}}
    private ImageView image(int id){ImageView v=new ImageView(activity);v.setImageResource(id);v.setScaleType(ImageView.ScaleType.FIT_CENTER);return v;}
    private TextView label(String t){TextView v=new TextView(activity);v.setText(t);v.setTextColor(Color.WHITE);v.setGravity(Gravity.CENTER);v.setIncludeFontPadding(false);v.setTypeface(activity.getResources().getFont(R.font.din_pro_bold));v.setShadowLayer(1f,0,1f,0x99000000);return v;}
    private GradientDrawable bg(int color){GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(7*activity.getResources().getDisplayMetrics().density);return d;}
    public void update(JSONObject j){if(stage==null||j.optInt("session")!=session)return;if(j.optInt("help")==1){help.setText("Ждать помощи");helpInfo.setText(j.optString("message","Медики недоступны"));}}
    public void close(JSONObject j){if(!j.has("session")||j.optInt("session")==session)hide();}
    private void hide(){handler.removeCallbacksAndMessages(null);if(stage!=null){if(rays!=null)rays.clearAnimation();root.removeView(stage);stage=null;manager.setModalHud(false);}session=0;waiting=false;}
    public void reset(){hide();advertised=false;}
    private final class Stage extends ViewGroup {
        final ArrayList<int[]> bounds=new ArrayList<>();final HashMap<TextView,Integer> sizes=new HashMap<>();float scale,ox,oy;
        Stage(){super(activity);setClipChildren(false);}
        void place(View v,int x,int y,int w,int h,int ts){bounds.add(new int[]{x,y,w,h});if(ts>0)sizes.put((TextView)v,ts);addView(v);}
        protected void onMeasure(int ws,int hs){int w=MeasureSpec.getSize(ws),h=MeasureSpec.getSize(hs);setMeasuredDimension(w,h);scale=Math.min(w/1600f,h/720f);ox=(w-1600*scale)/2;oy=(h-720*scale)/2;for(java.util.Map.Entry<TextView,Integer> e:sizes.entrySet())e.getKey().setTextSize(TypedValue.COMPLEX_UNIT_PX,Math.max(1,e.getValue()*scale));for(int i=0;i<getChildCount();i++){int[] b=bounds.get(i);getChildAt(i).measure(MeasureSpec.makeMeasureSpec(Math.max(1,Math.round(b[2]*scale)),MeasureSpec.EXACTLY),MeasureSpec.makeMeasureSpec(Math.max(1,Math.round(b[3]*scale)),MeasureSpec.EXACTLY));}}
        protected void onLayout(boolean c,int l,int t,int r,int b){for(int i=0;i<getChildCount();i++){int[] p=bounds.get(i);View v=getChildAt(i);int x=Math.round(ox+p[0]*scale),y=Math.round(oy+p[1]*scale);v.layout(x,y,x+v.getMeasuredWidth(),y+v.getMeasuredHeight());}}
    }
}
