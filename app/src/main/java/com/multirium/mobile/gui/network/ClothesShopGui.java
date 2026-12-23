package com.multirium.mobile.gui.network;

import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.SystemClock;
import android.text.TextUtils;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.TextView;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
import java.util.Locale;

/** Clothes fitting room and detached accessory model viewer. */
final class ClothesShopGui implements ServerGuiManager.Screen {
    private final Samp activity; private final FrameLayout root; private final ServerGuiManager manager;
    private FrameLayout overlay,canvas,dialog;
    private int session,rev,index,count,price,money,model; private boolean owned,available,accessory;
    // V1.67 sends model but no category. Its clothing and accessory IDs are disjoint.
    // Prefer explicit kind if newer server provides it.
    private static final int[] ACCESSORY_MODELS={830,907,1222,1663,1670,1733,2200,2201,2208,2256,2314,2315,2316,2358,2359,2363,2364,5767,5768,5769,5770,5778,5809,5811,5869,5872,5873,5874,5916,5918,6447,6602,6603,6605,10971,10973,10974,10975,10976,10977,10978,10979,10980,10981,10982,10998,10999,11000,11001,11002,11003,11004,11005,11006,11007,14801,14802,14809,14821,14822,14825,14826,14827,17571,17976,17995,18632,18642,18645,18647,18648,18649,18650,18651,18652,18653,18654,18911,18912,18913,18914,18915,18916,18917,18918,18919,18920,18926,18927,18928,18929,18930,18931,18932,18933,18934,18935,18936,18937,18938,18952,18964,18965,18966,18974,18976,18977,18978,18979,19036,19065,19067,19068,19069,19095,19096,19097,19098,19114,19115,19528,19559,19560,19561};
    private String name=""; private float scale; private long lastSent;
    ClothesShopGui(Samp a,FrameLayout r,ServerGuiManager m){activity=a;root=r;manager=m;}
    private int px(float n){return Math.max(1,Math.round(n*scale));}
    private GradientDrawable bg(int color,int radius){GradientDrawable b=new GradientDrawable();b.setColor(color);b.setCornerRadius(px(radius));return b;}
    private void put(FrameLayout p,View v,int x,int y,int w,int h){FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(px(w),px(h));lp.leftMargin=Math.round(x*scale);lp.topMargin=Math.round(y*scale);p.addView(v,lp);}
    private TextView text(String str,int size,boolean bold){TextView v=new TextView(activity);v.setText(str);v.setTextColor(Color.WHITE);v.setTextSize(TypedValue.COMPLEX_UNIT_PX,px(size));v.setGravity(Gravity.CENTER);v.setIncludeFontPadding(false);v.setTypeface(Typeface.DEFAULT,bold?Typeface.BOLD:Typeface.NORMAL);return v;}
    private ImageView image(FrameLayout p,int res,int x,int y,int w,int h){ImageView v=new ImageView(activity);v.setImageResource(res);v.setScaleType(ImageView.ScaleType.FIT_XY);put(p,v,x,y,w,h);return v;}
    private void icon(int res,String desc,int x,int y,int w,int h,boolean enabled,Runnable fn){ImageView v=image(canvas,res,x,y,w,h);v.setContentDescription(desc);v.setAlpha(enabled?1f:0.4f);v.setOnClickListener(t->{if(enabled)fn.run();});}
    private String rub(int n){return String.format(Locale.US,"%,d",n).replace(',','.');}
    private void send(int a){if(session<=0)return;long now=SystemClock.uptimeMillis();if(a!=0&&now-lastSent<350)return;lastSent=now;try{JSONObject j=new JSONObject();j.put("session",session);j.put("rev",rev);j.put("action",a);manager.send(ServerGuiManager.CLOTHES_SHOP,j);}catch(Exception ignored){}}
    public void show(JSONObject d){update(d);}
    public void update(JSONObject d){int s=d.optInt("session");if(s<=0)return;if(session!=s)lastSent=0;session=s;rev=d.optInt("rev");index=d.optInt("index");count=d.optInt("count");price=d.optInt("price");money=d.optInt("money");owned=d.optInt("owned")==1;available=d.optInt("available")==1;model=d.optInt("model",-1);accessory=d.has("kind")?d.optInt("kind",0)>0:java.util.Arrays.binarySearch(ACCESSORY_MODELS,model)>=0;name=d.optString("name","Одежда");render();}
    private void render(){
        if(root.getWidth()<=0||root.getHeight()<=0){root.post(()->{if(session!=0&&root.getWidth()>0&&root.getHeight()>0)render();});return;}
        if(overlay!=null)root.removeView(overlay);dialog=null;scale=Math.min(root.getWidth()/1536f,root.getHeight()/674f);
        overlay=new FrameLayout(activity);overlay.setClickable(true);overlay.setBackgroundColor(accessory?0xff17232d:0x23000000);root.addView(overlay,new FrameLayout.LayoutParams(-1,-1));overlay.bringToFront();manager.setModalHud(true);
        canvas=new FrameLayout(activity);overlay.addView(canvas,new FrameLayout.LayoutParams(px(1536),px(674),Gravity.CENTER));
        if(accessory){
            // Opaque showroom hides the live fitting-room player, even while the
            // server retains its existing ShopFit/purchase/equip logic.
            GradientDrawable showroom=new GradientDrawable(GradientDrawable.Orientation.TL_BR,new int[]{0xff223644,0xff101920});
            overlay.setBackground(showroom);
            TextView heading=text("АКСЕССУАРЫ",27,true);put(canvas,heading,518,45,500,40);
            ImageView preview=ModelPreview.product(activity,model,2,0,true,true);
            put(canvas,preview,518,102,500,392);
            TextView pos=text(index+" / "+count+"  ·  Свайп для осмотра",16,false);pos.setTextColor(0xffafc6d6);put(canvas,pos,518,480,500,28);
        }
        icon(R.drawable.lr_autoshop_exit_button,"Выход",1375,60,100,100,true,()->send(0));
        icon(R.drawable.lr_autoshop_left_button,"Предыдущий",61,515,100,100,index>1,()->send(1));
        icon(R.drawable.lr_autoshop_right_button,"Следующий",191,515,100,100,index<count,()->send(2));
        TextView title=text(name,22,false);title.setMaxLines(2);title.setEllipsize(TextUtils.TruncateAt.END);title.setPadding(px(12),0,px(12),0);title.setBackground(bg(0x961d1d1d,49));put(canvas,title,583,515,370,98);
        FrameLayout buy=new FrameLayout(activity);put(canvas,buy,1216,513,260,100);image(buy,R.drawable.lr_autoshop_buy_button_bg,0,0,260,100);
        TextView cost=text(owned?"Уже куплено":"Стоимость",16,false);cost.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);put(buy,cost,28,21,140,22);
        TextView sum=text(owned?"Надеть":rub(price),26,true);sum.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);put(buy,sum,28,43,143,34);
        buy.setContentDescription(owned?"Надеть":"Купить за "+rub(price)+" рублей");buy.setAlpha(available?1f:0.45f);buy.setOnClickListener(v->{if(!available)manager.notifyLocal("Аксессуар несовместим с текущей одеждой",2);else confirm();});
        if(!available){TextView tip=text("Нет настройки крепления для текущего скина",17,false);tip.setBackground(bg(0xb3222222,12));put(canvas,tip,528,470,480,34);}
    }
    private void confirm(){if(overlay==null||dialog!=null)return;FrameLayout shade=new FrameLayout(activity);dialog=shade;shade.setBackgroundColor(0x66000000);shade.setClickable(true);overlay.addView(shade,new FrameLayout.LayoutParams(-1,-1));FrameLayout p=new FrameLayout(activity);p.setBackground(bg(0xff202226,23));shade.addView(p,new FrameLayout.LayoutParams(px(710),px(310),Gravity.CENTER));
        TextView h=text(owned?"Гардероб":"Покупка",29,true);h.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);put(p,h,30,22,650,40);
        TextView detail=text(owned?"Надеть «"+name+"»?":"Купить «"+name+"» за "+rub(price)+" рублей?\n\nВаш баланс: "+rub(money)+" рублей.",21,false);detail.setGravity(Gravity.START|Gravity.TOP);put(p,detail,30,80,650,125);
        TextView yes=text(owned?"Надеть":"Купить",23,true);yes.setBackground(bg(0xff42963e,19));put(p,yes,30,220,318,65);yes.setOnClickListener(v->{dismiss();send(3);});
        TextView no=text("Отмена",23,true);no.setBackground(bg(0xff292b30,19));put(p,no,364,220,318,65);no.setOnClickListener(v->dismiss());
    }
    private void dismiss(){if(dialog!=null&&overlay!=null)overlay.removeView(dialog);dialog=null;}
    boolean back(){if(session<=0)return false;if(dialog!=null)dismiss();else send(0);return true;}
    public void close(JSONObject d){reset();}
    public void reset(){if(overlay!=null){root.removeView(overlay);manager.setModalHud(false);}overlay=canvas=dialog=null;session=0;lastSent=0;}
}
