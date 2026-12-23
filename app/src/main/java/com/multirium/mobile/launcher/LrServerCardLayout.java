package com.multirium.mobile.launcher;

import android.content.Context;
import android.graphics.drawable.GradientDrawable;
import android.util.AttributeSet;
import android.util.TypedValue;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;
import com.multirium.mobile.R;
import java.util.IdentityHashMap;

/** Card geometry in the original 416 x 185 reference coordinate space. */
public final class LrServerCardLayout extends FrameLayout {
    private static final float REF_WIDTH = 416f, REF_HEIGHT = 185f;
    private final IdentityHashMap<View, Spec> specs = new IdentityHashMap<>();
    private int startColor = 0xff70632a, endColor = 0xff62551e, edgeColor = 0xffa99c61;
    private boolean chosen, hasBonus;
    private int styledWidth = -1;
    private GradientDrawable cardBackground;

    private static final class Spec {
        final int w, h, x, y;
        final float textSize;
        Spec(View v) {
            LayoutParams p = (LayoutParams) v.getLayoutParams();
            w=p.width; h=p.height; x=p.leftMargin; y=p.topMargin;
            textSize=v instanceof TextView ? ((TextView)v).getTextSize() : 0f;
        }
    }
    public LrServerCardLayout(Context c, AttributeSet a) { super(c,a); }
    @Override protected void onFinishInflate() {
        super.onFinishInflate();
        for (int i=0;i<getChildCount();i++) { View v=getChildAt(i); specs.put(v,new Spec(v)); }
        cardBackground=new GradientDrawable();
        cardBackground.setOrientation(GradientDrawable.Orientation.TL_BR);
        setBackground(cardBackground);
    }
    public void setAppearance(int start, int end, int edge, boolean selected, boolean bonus) {
        startColor=start; endColor=end; edgeColor=edge; chosen=selected; hasBonus=bonus;
        styledWidth=-1; applyStyle(getWidth()); requestLayout();
    }
    private void applyStyle(int width) {
        if (width<=0 || styledWidth==width || cardBackground==null) return;
        styledWidth=width;
        float s=width/REF_WIDTH;
        cardBackground.setColors(new int[]{startColor,endColor});
        cardBackground.setCornerRadius(13*s);
        cardBackground.setStroke(Math.max(1,Math.round((chosen?4:3)*s)),chosen?0xffeee9d2:edgeColor);
        View b=findViewById(R.id.lr42_server_bonus);
        GradientDrawable red=new GradientDrawable(); red.setColor(0xffff003e); red.setCornerRadius(9*s);
        b.setBackground(red);
    }
    @Override protected void onMeasure(int widthSpec,int heightSpec) {
        int width=MeasureSpec.getSize(widthSpec);
        float scale=width/REF_WIDTH;
        if(width>0) {
            applyStyle(width);
            for(int i=0;i<getChildCount();i++) {
                View v=getChildAt(i); Spec a=specs.get(v); if(a==null) continue;
                LayoutParams p=(LayoutParams)v.getLayoutParams();
                int referenceWidth=v.getId()==R.id.launcherServersItemName && hasBonus ? 250 : a.w;
                p.width=Math.max(1,Math.round(referenceWidth*scale)); p.height=Math.max(1,Math.round(a.h*scale));
                p.leftMargin=Math.round(a.x*scale); p.topMargin=Math.round(a.y*scale);
                if(a.textSize>0 && v instanceof TextView) {
                    TextView t=(TextView)v; float size=a.textSize*scale;
                    if(Math.abs(t.getTextSize()-size)>.1f) t.setTextSize(TypedValue.COMPLEX_UNIT_PX,size);
                }
            }
        }
        super.onMeasure(widthSpec, MeasureSpec.makeMeasureSpec(Math.max(1,Math.round(REF_HEIGHT*scale)),MeasureSpec.EXACTLY));
    }
}
