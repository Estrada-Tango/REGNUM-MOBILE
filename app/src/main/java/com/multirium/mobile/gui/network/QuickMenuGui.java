package com.multirium.mobile.gui.network;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.content.res.ColorStateList;
import android.view.Gravity;
import android.view.View;
import android.view.KeyEvent;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.TextView;
import android.util.TypedValue;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import java.nio.charset.StandardCharsets;
public final class QuickMenuGui {
 private static final String[] NAMES={"Навигатор","Меню","Инвентарь","Анимации","Донат","Автомобили","Жалоба","Промокод","Игроки","Семья","Достижения","AXIOM PASS"};
 private static final int[] ICONS={R.drawable.lr_game_menu_menu_icon_gps,R.drawable.lr_game_menu_menu_icon_mm,R.drawable.lr_game_menu_menu_icon_inv,R.drawable.lr_game_menu_menu_icon_anim,R.drawable.lr_game_menu_br_menu_ruble,R.drawable.lr_game_menu_menu_icon_car,R.drawable.lr_game_menu_menu_report_icon,R.drawable.lr_game_menu_menu_promocode_icon,R.drawable.lr_game_menu_players_icon,R.drawable.lr_game_menu_menu_icon_family,R.drawable.lr_game_menu_menu_icon_achivments,R.drawable.lr_game_menu_menu_icon_battlepass};
 private final Samp activity; private final FrameLayout root;
 private FrameLayout overlay; private float scale;
 public QuickMenuGui(Samp activity,FrameLayout root){this.activity=activity;this.root=root;}
 private int px(float n){return Math.max(1,Math.round(n*scale));}
 private void put(FrameLayout parent,View child,int x,int y,int w,int h){FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(px(w),px(h));lp.leftMargin=Math.round(x*scale);lp.topMargin=Math.round(y*scale);parent.addView(child,lp);}
 private TextView text(String value,int size,int gravity){TextView v=new TextView(activity);v.setText(value);v.setTextColor(Color.WHITE);v.setTextSize(TypedValue.COMPLEX_UNIT_PX,px(size));v.setTypeface(activity.getResources().getFont(R.font.din_pro_bold));v.setGravity(gravity);v.setIncludeFontPadding(false);v.setSingleLine(true);return v;}
 private ImageView image(int res){ImageView v=new ImageView(activity);v.setImageResource(res);v.setScaleType(ImageView.ScaleType.FIT_CENTER);return v;}
 private RippleDrawable tileBackground(){GradientDrawable d=new GradientDrawable();d.setColor(0x95000000);d.setCornerRadius(px(10));GradientDrawable mask=new GradientDrawable();mask.setColor(Color.WHITE);mask.setCornerRadius(px(10));return new RippleDrawable(ColorStateList.valueOf(0x44FFD21E),d,mask);}
 public void toggle(){if(!back())show();}
 public void show(){if(overlay!=null||root.getWidth()<=0||root.getHeight()<=0||activity.isFinishing())return;
  scale=Math.min(root.getWidth()/1536f,root.getHeight()/674f);
  overlay=new FrameLayout(activity);overlay.setClickable(true);overlay.setFocusableInTouchMode(true);overlay.setBackgroundColor(0x66000000);root.addView(overlay,new FrameLayout.LayoutParams(-1,-1));
  FrameLayout canvas=new FrameLayout(activity);overlay.addView(canvas,new FrameLayout.LayoutParams(px(1536),px(674),Gravity.CENTER));
  put(canvas,text("Меню",48,Gravity.START|Gravity.CENTER_VERTICAL),116,39,360,57);
  View line=new View(activity);line.setBackgroundColor(0xddffffff);put(canvas,line,230,99,1072,2);
  ImageView close=image(R.drawable.lr_game_menu_cross);close.setPadding(px(12),px(12),px(12),px(12));close.setContentDescription("Закрыть меню");put(canvas,close,1354,26,80,80);close.setOnClickListener(v->back());
  for(int i=0;i<NAMES.length;i++){final int index=i;int x=143+(i%4)*327,y=129+(i/4)*175;FrameLayout cell=new FrameLayout(activity);cell.setBackground(tileBackground());cell.setClickable(true);cell.setFocusable(true);cell.setContentDescription(NAMES[i]);put(canvas,cell,x,y,272,149);put(cell,image(ICONS[i]),104,32,64,62);put(cell,text(NAMES[i],20,Gravity.CENTER),4,110,264,31);cell.setOnClickListener(v->choose(index));}
  overlay.bringToFront();overlay.requestFocus();
 }
 private void command(String cmd){activity.sendCommand(cmd.getBytes(StandardCharsets.US_ASCII));}
 private void choose(int i){if(!back())return;switch(i){case 0:command("/gps");break;case 1:command("/call1");break;case 2:activity.requestInventory();break;case 3:command("/call2");break;case 4:activity.requestDonate();break;case 5:command("/car");break;case 6:command("/call3");break;case 7:command("/call4");break;case 8:activity.toggleTab();break;case 9:command("/call5");break;case 10:command("/call6");break;case 11:command("/call7");break;}}
 public boolean back(){if(overlay==null)return false;root.removeView(overlay);overlay=null;return true;}
 public boolean handleKey(KeyEvent event){if(overlay==null)return false;int code=event.getKeyCode();if(code==KeyEvent.KEYCODE_VOLUME_UP||code==KeyEvent.KEYCODE_VOLUME_DOWN||code==KeyEvent.KEYCODE_VOLUME_MUTE)return false;if(event.getAction()==KeyEvent.ACTION_DOWN&&code==KeyEvent.KEYCODE_BACK)back();return true;}
}
