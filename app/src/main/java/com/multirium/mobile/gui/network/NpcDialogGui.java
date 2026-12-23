package com.multirium.mobile.gui.network;

import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.TextView;
import android.util.TypedValue;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
import org.json.JSONArray;

/** Cinematic dialogue; no avatar or camera manipulation. All choices use server-issued IDs. */
final class NpcDialogGui implements ServerGuiManager.Screen {
    private final Samp activity; private final FrameLayout root; private final ServerGuiManager manager;
    private Stage stage; private int session; private boolean advertised;
    NpcDialogGui(Samp activity,FrameLayout root,ServerGuiManager manager){this.activity=activity;this.root=root;this.manager=manager;}
    void advertise(){if(advertised)return;advertised=true;try{JSONObject j=new JSONObject();j.put("hello",1);manager.send(70,j);}catch(Exception ignored){}}
    public void show(JSONObject data){int token=data.optInt("session",0);JSONArray buttons=data.optJSONArray("buttons");if(buttons==null){buttons=new JSONArray();try{JSONObject a=new JSONObject();a.put("id",0);a.put("text",data.optString("left","Пропустить"));buttons.put(a);if(!data.optString("right","").isEmpty()){JSONObject b=new JSONObject();b.put("id",1);b.put("text",data.optString("right"));buttons.put(b);}}catch(Exception ignored){return;}}if(token<=0||buttons==null||buttons.length()<1||buttons.length()>2)return;hide();if(activity.mChat!=null)activity.mChat.resetBinder();session=token;stage=new Stage();stage.setClickable(true);stage.setElevation(100f);stage.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_YES);
        View panel=new View(activity);panel.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,new int[]{0xb900151b,0x9900151b,0xc500151b}));stage.place(panel,0,445,1536,229,0);
        TextView name=label(data.optString("name",""),true);stage.place(name,180,456,1176,42,21);
        View line1=new View(activity);line1.setBackground(new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,new int[]{0x0013abc4,0xff38bed8}));stage.place(line1,364,512,390,3,0);
        View line2=new View(activity);line2.setBackground(new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,new int[]{0xff38bed8,0x0013abc4}));stage.place(line2,782,512,390,3,0);
        android.widget.ImageView logo=new android.widget.ImageView(activity);logo.setImageResource(R.drawable.lr_game_hud_overlays_server_logo);logo.setColorFilter(0xff47c4de);logo.setScaleType(android.widget.ImageView.ScaleType.FIT_CENTER);stage.place(logo,754,501,28,28,0);
        TextView body=label(data.optString("text",""),false);body.setMaxLines(5);stage.place(body,240,535,1056,112,17);
        for(int i=0;i<buttons.length();i++){JSONObject choice=buttons.optJSONObject(i);if(choice==null)continue;int id=choice.optInt("id",-1);if(id<0)continue;int x=buttons.length()==1?495:(i==0?130:865);FrameLayout button=new FrameLayout(activity);button.setBackground(new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,new int[]{0x00000000,0x95000000,0x95000000,0x00000000}));stage.place(button,x,302,540,72,0);TextView title=label(choice.optString("text",""),true);button.addView(title,new FrameLayout.LayoutParams(-1,-1));stage.sizes.put(title,20);SpeechIcon icon=new SpeechIcon();stage.place(icon,x+38,310,54,49,0);button.setContentDescription(choice.optString("text"));button.setOnClickListener(v->choose(id));}
        root.addView(stage,new FrameLayout.LayoutParams(-1,-1));manager.setModalHud(true);
    }
    private TextView label(String t,boolean bold){TextView v=new TextView(activity);v.setText(t);v.setTextColor(Color.WHITE);v.setGravity(Gravity.CENTER);v.setIncludeFontPadding(false);v.setTypeface(activity.getResources().getFont(bold?R.font.din_pro_bold:R.font.visby_round_cf_extra_bold));v.setShadowLayer(1f,0,1f,0x88000000);return v;}
    private void choose(int id){if(stage==null)return;int token=session;hide();try{JSONObject j=new JSONObject();j.put("session",token);j.put("action",id);manager.send(70,j);}catch(Exception ignored){}}
    boolean back(){if(stage==null)return false;choose(0);return true;}
    private void hide(){if(stage!=null){root.removeView(stage);stage=null;manager.setModalHud(false);}session=0;}
    public void update(JSONObject data){if(stage!=null&&data.optInt("session")==session)show(data);}
    public void close(JSONObject data){if(!data.has("session")||data.optInt("session")==session)hide();}
    public void reset(){hide();advertised=false;}
    private final class SpeechIcon extends View {
        final android.graphics.Paint paint=new android.graphics.Paint(3);
        SpeechIcon(){super(activity);setClickable(false);setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);}
        protected void onDraw(android.graphics.Canvas c){c.save();c.scale(getWidth()/54f,getHeight()/49f);paint.setColor(Color.WHITE);c.drawOval(1,1,53,43,paint);android.graphics.Path tail=new android.graphics.Path();tail.moveTo(37,34);tail.lineTo(51,48);tail.quadTo(30,46,25,39);tail.close();c.drawPath(tail,paint);paint.setColor(0xff777777);for(int i=0;i<3;i++)c.drawCircle(17+i*10,22,3.3f,paint);c.restore();}
    }
    private final class Stage extends ViewGroup {
        final java.util.ArrayList<int[]> bounds=new java.util.ArrayList<>();final java.util.HashMap<TextView,Integer> sizes=new java.util.HashMap<>();float sx,sy,s;
        Stage(){super(activity);}
        void place(View v,int x,int y,int w,int h,int ts){bounds.add(new int[]{x,y,w,h});if(ts>0&&v instanceof TextView)sizes.put((TextView)v,ts);addView(v);}
        protected void onMeasure(int ws,int hs){int w=MeasureSpec.getSize(ws),h=MeasureSpec.getSize(hs);setMeasuredDimension(w,h);sx=w/1536f;sy=h/674f;s=Math.min(sx,sy);for(java.util.Map.Entry<TextView,Integer> e:sizes.entrySet())e.getKey().setTextSize(TypedValue.COMPLEX_UNIT_PX,Math.max(1,e.getValue()*s));for(int i=0;i<getChildCount();i++){int[] b=bounds.get(i);getChildAt(i).measure(MeasureSpec.makeMeasureSpec(Math.max(1,Math.round(b[2]*sx)),MeasureSpec.EXACTLY),MeasureSpec.makeMeasureSpec(Math.max(1,Math.round(b[3]*sy)),MeasureSpec.EXACTLY));}}
        protected void onLayout(boolean c,int l,int t,int r,int b){for(int i=0;i<getChildCount();i++){int[] p=bounds.get(i);View v=getChildAt(i);int x=Math.round(p[0]*sx),y=Math.round(p[1]*sy);v.layout(x,y,x+v.getMeasuredWidth(),y+v.getMeasuredHeight());}}
    }
}
