package com.multirium.mobile.launcher;

import android.content.Context;
import android.util.AttributeSet;
import android.util.TypedValue;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;
import java.util.IdentityHashMap;

/** Uniform reference-space scaling. Forms stay centered, HUD-like pages anchor to edges. */
public class LrScaledLayout extends FrameLayout {
    private static final float REF_W=1822f, REF_H=800f;
    private final IdentityHashMap<View, Spec> specs = new IdentityHashMap<>();
    private boolean edgeAnchored;
    private static class Spec {
        final int w,h,x,y; final float text;
        Spec(View v) { LayoutParams p=(LayoutParams)v.getLayoutParams(); w=p.width; h=p.height; x=p.leftMargin; y=p.topMargin; text=v instanceof TextView ? ((TextView)v).getTextSize():0; }
    }
    public LrScaledLayout(Context c) { super(c); }
    public LrScaledLayout(Context c, AttributeSet a) { super(c,a); }
    public LrScaledLayout(Context c, AttributeSet a,int s) { super(c,a,s); }
    public void setEdgeAnchored(boolean value) { if(edgeAnchored!=value){edgeAnchored=value;requestLayout();} }
    @Override protected void onFinishInflate() {
        super.onFinishInflate();
        for(int i=0;i<getChildCount();i++) { View v=getChildAt(i); specs.put(v,new Spec(v)); }
    }
    @Override protected void onMeasure(int wSpec,int hSpec) {
        int width=MeasureSpec.getSize(wSpec),height=MeasureSpec.getSize(hSpec);
        float scale=Math.min(width/REF_W,height/REF_H);
        if(scale>0) {
            float extraX=Math.max(0,width-REF_W*scale),extraY=Math.max(0,height-REF_H*scale);
            for(int i=0;i<getChildCount();i++) {
                View v=getChildAt(i); Spec s=specs.get(v); if(s==null) continue; // full-screen media inserted after inflation
                LayoutParams p=(LayoutParams)v.getLayoutParams();
                p.width=s.w<0?s.w:Math.max(1,Math.round(s.w*scale));
                p.height=s.h<0?s.h:Math.max(1,Math.round(s.h*scale));
                float ox=s.w==LayoutParams.MATCH_PARENT?0:(edgeAnchored?(s.x+s.w*.5f>=REF_W*.5f?extraX:0):extraX*.5f);
                float oy=s.h==LayoutParams.MATCH_PARENT?0:(edgeAnchored?(s.y+s.h*.5f>=REF_H*.5f?extraY:0):extraY*.5f);
                p.leftMargin=Math.round(s.x*scale+ox); p.topMargin=Math.round(s.y*scale+oy);
                if(s.text>0 && v instanceof TextView) {
                    TextView t=(TextView)v; float size=s.text*scale;
                    if(Math.abs(t.getTextSize()-size)>.25f) t.setTextSize(TypedValue.COMPLEX_UNIT_PX,size);
                }
            }
        }
        super.onMeasure(wSpec,hSpec);
    }
}
