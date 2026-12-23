package com.multirium.mobile.gui.network;

import android.graphics.Color;
import android.graphics.Typeface;
import android.view.Gravity;
import android.view.View;
import android.widget.*;
import android.util.TypedValue;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
import java.util.Arrays;
import java.util.Locale;

/** Native 24/7 overlay. Catalog and transaction result are server-authoritative. */
final class ConvenienceShopGui implements ServerGuiManager.Screen {
    private static final int[] IDS={1,3,4,12,2,6,11};
    private static final String[] NAMES={"Номер SIM","Аптечка","Ремкомплект","Адреналин","Бургер","Сэндвич","Пицца"};
    private static final String[] ICONS={"inv_simcard","inv_heal","inv_repair","inv_adrenaline","inv_burger","inv_sandwith","inv_pizza"};
    private static final int[] LIMIT={1,10,5,10,20,20,10};
    private final int[] prices=new int[IDS.length], counts=new int[IDS.length];
    private final Samp activity; private final FrameLayout root; private final ServerGuiManager manager;
    private FrameLayout overlay,canvas,cart; private TextView balance,total; private TextView[] badges=new TextView[IDS.length];
    private ImageView pay; private int session,rev,money,stock; private boolean pending; private float scale;
    private final Typeface header,body;
    ConvenienceShopGui(Samp a,FrameLayout r,ServerGuiManager m){activity=a;root=r;manager=m;header=a.getResources().getFont(R.font.akrobat_extra_bold);body=a.getResources().getFont(R.font.montserrat_medium);}
    private int px(float n){return Math.max(1,Math.round(n*scale));}
    private void put(FrameLayout p,View v,int x,int y,int w,int h){FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(px(w),px(h));lp.leftMargin=Math.round(x*scale);lp.topMargin=Math.round(y*scale);p.addView(v,lp);}
    private TextView text(String s,int size,boolean bold,int gravity){TextView v=new TextView(activity);v.setText(s);v.setTextSize(TypedValue.COMPLEX_UNIT_PX,px(size));v.setTextColor(Color.WHITE);v.setTypeface(bold?header:body);v.setIncludeFontPadding(false);v.setGravity(gravity);return v;}
    private ImageView image(FrameLayout p,int res,int x,int y,int w,int h,boolean stretch){ImageView v=new ImageView(activity);v.setImageResource(res);v.setScaleType(stretch?ImageView.ScaleType.FIT_XY:ImageView.ScaleType.FIT_CENTER);put(p,v,x,y,w,h);return v;}
    private int itemIcon(int i){return activity.getResources().getIdentifier("lr_game_inventory_"+ICONS[i],"drawable",activity.getPackageName());}
    private String rub(long n){return String.format(Locale.US,"%,d",n).replace(',','.')+"₽";}
    private long sum(){long n=0;for(int i=0;i<IDS.length;i++)n+=(long)prices[i]*counts[i];return n;}
    private int units(){int n=0;for(int q:counts)n+=q;return n;}
    private boolean payable(){return !pending&&units()>0&&units()<=stock&&sum()<=money;}
    private void change(int i,int delta){if(pending)return;int n=counts[i]+delta;if(n>=0&&n<=LIMIT[i]&&units()+delta<=stock){counts[i]=n;refresh();}else manager.notifyLocal("Недостаточно продукции или превышен лимит",2);}
    private void send(int action){if(session<=0)return;try{JSONObject j=new JSONObject();j.put("session",session);j.put("rev",rev);j.put("action",action);if(action==1)for(int i=0;i<IDS.length;i++)j.put("q"+IDS[i],counts[i]);manager.send(ServerGuiManager.CONVENIENCE_SHOP,j);}catch(Exception ignored){}}
    public void show(JSONObject d){int s=d.optInt("session");if(s<=0)return;reset();session=s;update(d);render();}
    public void update(JSONObject d){if(session==0||d.optInt("session")!=session||d.optInt("rev")<rev)return;rev=d.optInt("rev");money=d.optInt("money");stock=d.optInt("stock");for(int i=0;i<IDS.length;i++)prices[i]=d.optInt("p"+IDS[i]);if(d.optInt("result")==1){Arrays.fill(counts,0);manager.notifyLocal("Покупка завершена!",3);}else if(d.optInt("result")==-1)manager.notifyLocal("Покупка не выполнена: проверьте деньги, продукцию и инвентарь",2);pending=false;if(overlay!=null)refresh();}
    private void render(){if(root.getWidth()<=0||root.getHeight()<=0){root.post(()->{if(session!=0&&root.getWidth()>0&&root.getHeight()>0)render();});return;}if(overlay!=null)return;
        scale=Math.min(root.getWidth()/1536f,root.getHeight()/674f);overlay=new FrameLayout(activity);overlay.setClickable(true);overlay.setBackgroundColor(0x98000000);root.addView(overlay,new FrameLayout.LayoutParams(-1,-1));overlay.bringToFront();manager.setModalHud(true);
        canvas=new FrameLayout(activity);overlay.addView(canvas,new FrameLayout.LayoutParams(px(1536),px(674),Gravity.CENTER));
        image(canvas,R.drawable.lr247_switch_bg,79,60,418,95,true);image(canvas,R.drawable.lr247_switch_button_bg,86,67,145,81,true);put(canvas,text("Себе",20,false,Gravity.CENTER),86,67,145,81);
        TextView family=text("В семью",19,false,Gravity.CENTER),gang=text("В ОПГ",19,false,Gravity.CENTER);family.setAlpha(.38f);gang.setAlpha(.38f);put(canvas,family,234,67,130,81);put(canvas,gang,365,67,124,81);family.setOnClickListener(v->manager.notifyLocal("Покупки в семью пока недоступны",6));gang.setOnClickListener(v->manager.notifyLocal("Покупки в ОПГ пока недоступны",6));
        image(canvas,R.drawable.lr247_user_money,1080,60,275,95,true);balance=text("",43,true,Gravity.CENTER);put(canvas,balance,1080,64,275,80);image(canvas,R.drawable.lr247_cart_cart_item_your_balance_bg,1160,134,115,31,true);TextView lbl=text("Ваш баланс",15,false,Gravity.CENTER);lbl.setTextColor(0xff183c25);put(canvas,lbl,1160,134,115,31);
        image(canvas,R.drawable.lr247_exit,1360,60,96,96,true).setOnClickListener(v->back());
        ScrollView products=new ScrollView(activity);products.setFillViewport(false);products.setVerticalScrollBarEnabled(false);put(canvas,products,79,182,871,492);FrameLayout grid=new FrameLayout(activity);products.addView(grid,new ScrollView.LayoutParams(-1,px(((IDS.length+3)/4)*220)));
        for(int i=0;i<IDS.length;i++){final int index=i;int x=(i%4)*220,y=(i/4)*220;FrameLayout cell=new FrameLayout(activity);put(grid,cell,x,y,211,211);image(cell,R.drawable.lr247_cart_item_bg,0,0,211,211,true);image(cell,itemIcon(i),55,24,101,103,false);put(cell,text(rub(prices[i]),31,true,Gravity.START|Gravity.CENTER_VERTICAL),20,140,175,38);put(cell,text(NAMES[i],20,false,Gravity.START|Gravity.CENTER_VERTICAL),20,177,185,29);cell.setOnClickListener(v->change(index,1));image(cell,R.drawable.lr247_cart_item_info,165,14,32,32,true).setOnClickListener(v->manager.notifyLocal(NAMES[index]+" · "+rub(prices[index])+" за шт.",6));badges[i]=text("",19,true,Gravity.CENTER);put(cell,badges[i],10,10,52,30);}
        image(canvas,R.drawable.lr247_cart_bg,1001,183,455,360,true);put(canvas,text("КОРЗИНА",43,true,Gravity.START|Gravity.CENTER_VERTICAL),1034,201,370,60);
        ScrollView cartScroll=new ScrollView(activity);cartScroll.setVerticalScrollBarEnabled(false);put(canvas,cartScroll,1018,268,421,257);cart=new FrameLayout(activity);cartScroll.addView(cart,new ScrollView.LayoutParams(-1,px(257)));
        image(canvas,R.drawable.lr247_clear_cart,1001,553,92,92,true).setOnClickListener(v->{if(!pending){Arrays.fill(counts,0);refresh();}});pay=image(canvas,R.drawable.lr247_buy_button,1104,553,352,92,true);pay.setContentDescription("Купить товары");pay.setOnClickListener(v->{if(!payable())return;pending=true;refresh();send(1);final int s=session;overlay.postDelayed(()->{if(session==s&&pending){pending=false;refresh();manager.notifyLocal("Нет ответа сервера. Повторите покупку.",2);}},4000);});total=text("",39,true,Gravity.CENTER);put(canvas,total,1108,553,251,92);refresh();
    }
    private void refresh(){if(cart==null)return;balance.setText(rub(money));total.setText(rub(sum()));pay.setAlpha(payable()?1f:.45f);pay.setEnabled(payable());for(int i=0;i<IDS.length;i++)if(badges[i]!=null)badges[i].setText(counts[i]>0?"×"+counts[i]:"");cart.removeAllViews();int y=0;
        if(units()==0){cart.getLayoutParams().height=px(257);cart.requestLayout();image(cart,R.drawable.lr247_cart_empty_info,160,8,100,100,true);put(cart,text("В корзине пусто",23,false,Gravity.CENTER),0,111,420,39);TextView msg=text("Добавьте сюда товары, чтобы\nкупить их прямо сейчас или позже",17,false,Gravity.CENTER);msg.setAlpha(.7f);put(cart,msg,16,150,390,60);return;}
        for(int i=0;i<IDS.length;i++){if(counts[i]<=0)continue;final int index=i;image(cart,R.drawable.lr247_cart_cart_item_bg,0,y,420,57,true);image(cart,itemIcon(i),5,y+5,45,47,false);put(cart,text(NAMES[i],16,false,Gravity.START|Gravity.CENTER_VERTICAL),55,y+4,169,25);put(cart,text(rub((long)prices[i]*counts[i]),20,true,Gravity.START|Gravity.CENTER_VERTICAL),55,y+27,169,26);image(cart,R.drawable.lr247_cart_cart_item_minus,225,y+7,42,42,true).setOnClickListener(v->change(index,-1));image(cart,R.drawable.lr247_cart_cart_item_input_bg,271,y+7,87,42,true);put(cart,text(""+counts[i],24,true,Gravity.CENTER),271,y+7,87,42);image(cart,R.drawable.lr247_cart_cart_item_pluse,364,y+7,42,42,true).setOnClickListener(v->change(index,1));y+=64;}cart.getLayoutParams().height=px(Math.max(257,y));cart.requestLayout();}
    boolean back(){if(session<=0)return false;send(0);reset();return true;}
    public void close(JSONObject d){if(!d.has("session")||d.optInt("session")==session)reset();}
    public void reset(){if(overlay!=null){root.removeView(overlay);manager.setModalHud(false);}overlay=canvas=cart=null;balance=total=null;pay=null;Arrays.fill(badges,null);Arrays.fill(counts,0);session=rev=0;pending=false;}
}
