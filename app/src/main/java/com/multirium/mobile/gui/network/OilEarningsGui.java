package com.multirium.mobile.gui.network;

import android.graphics.*;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;

/** GUI 53: non-interactive top-center earnings HUD, attached to current HUD root. */
final class OilEarningsGui implements ServerGuiManager.Screen {
    private final Samp activity;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private EarningsView overlay;
    private int earned,level,xp;
    private final Runnable expire=()->reset();
    OilEarningsGui(Samp activity){this.activity=activity;}
    @Override public void show(JSONObject data){update(data);}
    @Override public void update(JSONObject data){
        earned=Math.max(0,data.optInt("earned"));level=Math.max(1,data.optInt("level",1));xp=Math.max(0,Math.min(100,data.optInt("xp")));
        if(activity.mHudManager==null||activity.mHudManager.viewGroup==null)return;
        ViewGroup hud=activity.mHudManager.viewGroup;
        if(overlay!=null && overlay.getParent()!=hud)reset();
        if(overlay==null){overlay=new EarningsView();hud.addView(overlay,new androidx.constraintlayout.widget.ConstraintLayout.LayoutParams(-1,-1));}
        overlay.bringToFront();overlay.invalidate();handler.removeCallbacks(expire);handler.postDelayed(expire,Math.max(1,Math.min(30,data.optInt("duration",8)))*1000L);
    }
    @Override public void close(JSONObject data){reset();}
    @Override public void reset(){handler.removeCallbacks(expire);if(overlay!=null){if(overlay.getParent() instanceof ViewGroup)((ViewGroup)overlay.getParent()).removeView(overlay);overlay=null;}}
    private final class EarningsView extends View {
        private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        EarningsView(){super(activity);setClickable(false);setFocusable(false);setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);}
        @Override protected void onDraw(Canvas c){
            float s=Math.min(getWidth()/1536f,getHeight()/674f);if(s<=0)return;
            c.save();c.translate((getWidth()-450*s)/2,0);c.scale(s,s);
            p.setShader(new LinearGradient(0,0,0,82,0xed074956,0xe9122c32,Shader.TileMode.CLAMP));c.drawRect(0,0,450,82,p);p.setShader(null);
            p.setColor(0xff142b31);c.drawRoundRect(12,65,438,77,6,6,p);
            p.setColor(0xffffd01c);if(xp>0)c.drawRoundRect(12,65,12+426*xp/100f,77,6,6,p);
            p.setColor(Color.WHITE);p.setTypeface(Typeface.create("sans-serif",Typeface.BOLD));p.setTextAlign(Paint.Align.LEFT);p.setTextSize(16);c.drawText("Заработано: "+earned+" рублей",12,29,p);
            p.setTextSize(14);c.drawText("Ваш уровень работника: "+level,12,53,p);
            p.setTextSize(10);p.setTextAlign(Paint.Align.CENTER);c.drawText(xp+".00 / 100",225,74,p);c.restore();
        }
    }
}
