package com.multirium.mobile.gui.network;

import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.SystemClock;
import android.text.TextUtils;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.*;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
import java.util.Locale;

/** Full-screen showroom overlay. The car is rendered in the game world. */
final class DealerGui implements ServerGuiManager.Screen {
    private final Samp activity; private final FrameLayout root; private final ServerGuiManager manager;
    private FrameLayout overlay, canvas, dialog; private JSONObject product;
    private int session,rev,index,count,color,price,money; private boolean drive,hidden; private long sent;
    private float scale;
    private static final int[] COLORS={0,1,3,6,79,86,7,10,12,16,24,36,53,64,76,94,101,125};
    DealerGui(Samp a,FrameLayout r,ServerGuiManager m){activity=a;root=r;manager=m;}
    private int px(float n){return Math.max(1,Math.round(n*scale));}
    private GradientDrawable bg(int c,int radius){GradientDrawable d=new GradientDrawable();d.setColor(c);d.setCornerRadius(px(radius));return d;}
    private TextView text(String str,int size,int c,boolean bold){TextView v=new TextView(activity);v.setText(str);v.setTextColor(c);v.setTextSize(TypedValue.COMPLEX_UNIT_PX,px(size));v.setGravity(Gravity.CENTER);v.setIncludeFontPadding(false);v.setTypeface(Typeface.DEFAULT,bold?Typeface.BOLD:Typeface.NORMAL);return v;}
    private void put(FrameLayout p,View v,int x,int y,int w,int h){FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(px(w),px(h));lp.leftMargin=Math.round(x*scale);lp.topMargin=Math.round(y*scale);p.addView(v,lp);}
    private TextView label(FrameLayout p,String str,int size,int c,boolean bold,int x,int y,int w,int h){TextView v=text(str,size,c,bold);v.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);put(p,v,x,y,w,h);return v;}
    private ImageView image(FrameLayout p,int res,int x,int y,int w,int h){ImageView v=new ImageView(activity);v.setImageResource(res);v.setScaleType(ImageView.ScaleType.FIT_XY);put(p,v,x,y,w,h);return v;}
    private void icon(int res,String desc,int x,int y,int w,int h,Runnable fn){ImageView v=image(canvas,res,x,y,w,h);v.setContentDescription(desc);v.setOnClickListener(t->fn.run());}
    private void button(FrameLayout p,String title,int c,int x,int y,int w,int h,Runnable fn){TextView v=text(title,22,Color.WHITE,true);v.setBackground(bg(c,19));put(p,v,x,y,w,h);v.setOnClickListener(t->fn.run());}
    private void send(int action,int value){if(session==0)return;long now=SystemClock.uptimeMillis();if(action!=0&&action!=5&&now-sent<350)return;sent=now;try{JSONObject j=new JSONObject();j.put("action",action);j.put("session",session);j.put("rev",rev);j.put("value",value);manager.send(ServerGuiManager.DEALER,j);}catch(Exception ignored){}}
    private String rub(int n){return String.format(Locale.US,"%,d",n);}
    private String name(){return product==null?"Транспорт":product.optString("name","Транспорт");}
    private String spec(String key,String suffix){if(product==null||!product.has(key)||product.isNull(key))return "—";String s=product.optString(key,"");return s.isEmpty()?"—":s+suffix;}
    private void stat(int res,String title,String value,int y){image(canvas,res,61,y,66,66);label(canvas,title,16,0xffdddddd,false,136,y+5,285,23);label(canvas,value,21,0xffeeeeee,false,136,y+28,285,28);}
    private void colorStep(int dir){int idx=0;for(int i=0;i<COLORS.length;i++)if(COLORS[i]==color){idx=i;break;}send(3,COLORS[(idx+dir+COLORS.length)%COLORS.length]);}
    public void show(JSONObject d){update(d);}
    public void update(JSONObject d){int newSession=d.optInt("session");if(newSession<=0)return;if(session!=newSession)hidden=false;session=newSession;rev=d.optInt("rev");index=d.optInt("index");count=d.optInt("count");color=d.optInt("color");price=d.optInt("price");money=d.optInt("money");drive=d.optInt("drive")==1;product=d.optJSONObject("product");render();}
    private void render(){
        if(root.getWidth()<=0||root.getHeight()<=0){root.post(()->{if(session!=0&&root.getWidth()>0&&root.getHeight()>0)render();});return;}
        if(overlay!=null)root.removeView(overlay);dialog=null;scale=Math.min(root.getWidth()/1536f,root.getHeight()/674f);overlay=new FrameLayout(activity);overlay.setClickable(!drive);root.addView(overlay,new FrameLayout.LayoutParams(-1,-1));overlay.bringToFront();manager.setModalHud(!drive);
        if(drive){TextView v=text("Завершить тест-драйв",22,Color.WHITE,true);v.setBackground(bg(0xe0b83d36,22));FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(px(310),px(60),Gravity.TOP|Gravity.CENTER_HORIZONTAL);lp.topMargin=px(14);overlay.addView(v,lp);v.setOnClickListener(w->send(5,0));return;}
        if(!hidden)overlay.setBackgroundColor(0x23000000);
        canvas=new FrameLayout(activity);overlay.addView(canvas,new FrameLayout.LayoutParams(px(1536),px(674),Gravity.CENTER));
        icon(R.drawable.lr_autoshop_view_button,hidden?"Показать интерфейс":"Скрыть интерфейс",61,60,100,100,()->{hidden=!hidden;render();});
        icon(R.drawable.lr_autoshop_exit_button,"Выйти",1375,60,100,100,()->back());if(hidden)return;
        stat(R.drawable.lr_autoshop_max_speed,"Максимальная скорость",spec("maxSpeed"," км/ч"),193);
        stat(R.drawable.lr_autoshop_acceleration,"Разгон от 0 до 100",spec("acceleration"," с."),266);
        stat(R.drawable.lr_autoshop_drive,"Привод",spec("driveType",""),339);
        stat(R.drawable.lr_autoshop_available,"Доступно к покупке",spec("stock",""),412);
        FrameLayout test=new FrameLayout(activity);put(canvas,test,61,513,260,100);image(test,R.drawable.lr_autoshop_test_drive_button_bg,0,0,260,100);put(test,text("Тест-драйв",24,Color.WHITE,true),0,0,260,100);test.setContentDescription("Тест-драйв");test.setOnClickListener(v->confirm(true));
        icon(R.drawable.lr_autoshop_left_button,"Предыдущий автомобиль",346,515,100,100,()->send(1,0));
        icon(R.drawable.lr_autoshop_right_button,"Следующий автомобиль",1092,515,100,100,()->send(2,0));
        TextView title=text(name(),23,0xffeeeeee,false);title.setBackground(bg(0xa51d1d1d,49));title.setMaxLines(2);title.setEllipsize(TextUtils.TruncateAt.END);title.setPadding(px(20),0,px(20),0);put(canvas,title,583,515,370,98);
        FrameLayout picker=new FrameLayout(activity);put(canvas,picker,1216,385,260,100);image(picker,R.drawable.lr_autoshop_color_picker,0,0,260,100);put(picker,text("Цвет",22,0xffeeeeee,false),65,0,130,100);
        ImageView l=image(picker,R.drawable.lr_autoshop_color_arrow_left_button,34,32,31,37);ImageView rr=image(picker,R.drawable.lr_autoshop_color_arrow_right_button,195,32,31,37);l.setContentDescription("Предыдущий цвет");rr.setContentDescription("Следующий цвет");View left=new View(activity),right=new View(activity);put(picker,left,0,0,85,100);put(picker,right,175,0,85,100);left.setContentDescription("Предыдущий цвет");right.setContentDescription("Следующий цвет");left.setOnClickListener(v->colorStep(-1));right.setOnClickListener(v->colorStep(1));
        FrameLayout buy=new FrameLayout(activity);put(canvas,buy,1216,513,260,100);image(buy,R.drawable.lr_autoshop_buy_button_bg,0,0,260,100);label(buy,"Стоимость",16,0xffeeeeee,false,28,21,137,22);label(buy,rub(price),26,0xffeeeeee,true,28,43,143,34);buy.setContentDescription("Купить за "+rub(price)+" рублей");buy.setOnClickListener(v->confirm(false));
    }
    private void confirm(boolean test){if(overlay==null||drive||dialog!=null)return;FrameLayout shade=new FrameLayout(activity);dialog=shade;shade.setBackgroundColor(0x55000000);shade.setClickable(true);overlay.addView(shade,new FrameLayout.LayoutParams(-1,-1));FrameLayout p=new FrameLayout(activity);p.setBackground(bg(0xff202226,23));shade.addView(p,new FrameLayout.LayoutParams(px(710),px(362),Gravity.CENTER));label(p,test?"Тест-драйв":"Покупка транспорта",29,Color.WHITE,true,30,26,650,40);
        TextView detail=label(p,test?"Вы действительно хотите начать проведение тест-драйва?\n\nТест-драйв бесплатный. Сядьте в автомобиль на улице — 30 секунд начнутся после посадки за руль.":"Вы действительно хотите купить "+name()+" за "+rub(price)+" рублей?\n\nВаш баланс: "+rub(money)+" рублей. Автомобиль будет добавлен в личный автопарк.",20,Color.WHITE,false,30,78,650,163);detail.setGravity(Gravity.TOP|Gravity.START);detail.setLineSpacing(px(4),1f);
        button(p,"Да",0xff42963e,30,261,318,68,()->{dismissDialog();send(test?6:4,0);});button(p,"Отмена",0xff292b30,364,261,318,68,this::dismissDialog);
    }
    private void dismissDialog(){if(dialog!=null&&overlay!=null)overlay.removeView(dialog);dialog=null;}
    boolean back(){if(session==0)return false;if(dialog!=null){dismissDialog();return true;}send(0,0);return true;}
    public void close(JSONObject d){reset();}
    public void reset(){if(overlay!=null){root.removeView(overlay);manager.setModalHud(false);}overlay=canvas=dialog=null;session=0;drive=hidden=false;}
}
