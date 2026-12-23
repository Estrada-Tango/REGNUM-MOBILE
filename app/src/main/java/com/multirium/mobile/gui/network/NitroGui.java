package com.multirium.mobile.gui.network;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.widget.*;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
/** Charge count comes from the authoritative server. */
final class NitroGui implements ServerGuiManager.Screen {
    private final Samp a;private final FrameLayout root;private final ServerGuiManager m;private FrameLayout view;private int charges,vehicle;private boolean modal;
    NitroGui(Samp a,FrameLayout r,ServerGuiManager m){this.a=a;root=r;this.m=m;}
    public void show(JSONObject d){update(d);}public void update(JSONObject d){vehicle=d.optInt("v");charges=d.optInt("nitro");draw();}
    void setModal(boolean b){modal=b;if(view!=null)view.setVisibility(b?View.GONE:View.VISIBLE);}
    private void draw(){if(view!=null)root.removeView(view);view=null;if(vehicle<=0||charges<=0||root.getWidth()<=0)return;float s=Math.min(root.getWidth()/1536f,root.getHeight()/674f);int size=Math.max(36,Math.round(58*s));view=new FrameLayout(a);GradientDrawable d=new GradientDrawable();d.setColor(0xbb123745);d.setCornerRadius(size/2f);view.setBackground(d);ImageView i=new ImageView(a);i.setImageResource(R.drawable.lr_tune_perfomance_tuning_nitro_icon);i.setScaleType(ImageView.ScaleType.FIT_CENTER);FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(size/2,size*2/3,Gravity.TOP|Gravity.CENTER_HORIZONTAL);view.addView(i,lp);TextView n=new TextView(a);n.setText("×"+charges);n.setTextColor(Color.WHITE);n.setGravity(Gravity.CENTER);n.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX,Math.max(10,14*s));view.addView(n,new FrameLayout.LayoutParams(-1,size/3,Gravity.BOTTOM));FrameLayout.LayoutParams p=new FrameLayout.LayoutParams(size,size,Gravity.TOP|Gravity.LEFT);p.leftMargin=Math.round(185*s);p.topMargin=Math.round(270*s);root.addView(view,p);view.setVisibility(modal?View.GONE:View.VISIBLE);view.setContentDescription("Нитро, зарядов "+charges);view.setOnClickListener(v->{try{JSONObject j=new JSONObject();j.put("action",1);m.send(ServerGuiManager.TUNE_PHYSICS,j);}catch(Exception ignored){}});}
    public void close(JSONObject d){reset();}public void reset(){if(view!=null)root.removeView(view);view=null;vehicle=charges=0;}
}
