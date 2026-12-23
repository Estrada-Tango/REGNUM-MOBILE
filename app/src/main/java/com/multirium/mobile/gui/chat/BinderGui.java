package com.multirium.mobile.gui.chat;

import android.app.Activity;
import android.app.Dialog;
import android.content.SharedPreferences;
import android.graphics.*;
import android.graphics.drawable.*;
import android.os.Handler;
import android.os.Looper;
import android.text.InputFilter;
import android.text.TextUtils;
import android.util.TypedValue;
import android.view.*;
import android.view.inputmethod.InputMethodManager;
import android.widget.*;
import com.multirium.mobile.R;
import org.json.*;
import java.util.ArrayList;

/** Local phrase library. The legacy string array is kept for compatibility; colours are parallel. */
final class BinderGui {
    interface Sender { void send(String message); }
    private static final int DEFAULT_COLOR=0xff008c87, LIMIT=24;
    private final Activity activity; private final SharedPreferences prefs; private final Sender sender;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private final ArrayList<String> phrases=new ArrayList<>(); private final ArrayList<Integer> colors=new ArrayList<>();
    private Dialog window, child; private LinearLayout rows; private FrameLayout stage; private float scale; private int width,height;
    private final Typeface font, din;
    BinderGui(Activity activity, SharedPreferences prefs, Sender sender) {
        this.activity=activity; this.prefs=prefs; this.sender=sender;
        font=activity.getResources().getFont(R.font.visby_round_cf_extra_bold); din=activity.getResources().getFont(R.font.din_pro_bold);
    }
    private int p(float x){return Math.max(1,Math.round(x*scale));}
    private GradientDrawable bg(int color,float radius){GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(p(radius));return d;}
    private TextView text(String value,float size,int color){TextView v=new TextView(activity);v.setText(value);v.setTypeface(font);v.setTextColor(color);v.setTextSize(TypedValue.COMPLEX_UNIT_PX,p(size));v.setGravity(Gravity.CENTER);v.setIncludeFontPadding(false);return v;}
    private void place(FrameLayout parent, View v,int x,int y,int w,int h){FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(p(w),p(h));lp.leftMargin=p(x);lp.topMargin=p(y);parent.addView(v,lp);}
    private void load(){phrases.clear();colors.clear();try{JSONArray a=new JSONArray(prefs.getString("flutter_chat_binder","[]"));JSONArray c=new JSONArray(prefs.getString("flutter_chat_binder_colors","[]"));for(int i=0;i<Math.min(a.length(),LIMIT);i++){phrases.add(a.getString(i));colors.add(c.optInt(i,DEFAULT_COLOR)|0xff000000);}}catch(Exception ignored){}}
    private void save(){prefs.edit().putString("flutter_chat_binder",new JSONArray(phrases).toString()).putString("flutter_chat_binder_colors",new JSONArray(colors).toString()).apply();}
    void open(){if(window!=null&&window.isShowing())return; if(activity.isFinishing())return; load();
        View decor=activity.getWindow().getDecorView();width=decor.getWidth();height=decor.getHeight();if(width<=0||height<=0)return;scale=Math.min(width/1536f,height/674f);
        window=new Dialog(activity,android.R.style.Theme_Material_NoActionBar);window.requestWindowFeature(Window.FEATURE_NO_TITLE);
        FrameLayout root=new FrameLayout(activity);root.setBackgroundColor(0x66000000); root.setClickable(true);
        stage=new FrameLayout(activity);GradientDrawable gradient=new GradientDrawable(GradientDrawable.Orientation.TL_BR,new int[]{0xe6000000,0xe6001015,0xd900354a});gradient.setCornerRadius(p(14));stage.setBackground(gradient);
        FrameLayout.LayoutParams center=new FrameLayout.LayoutParams(p(894),p(447),Gravity.CENTER);root.addView(stage,center);
        TextView title=text("БИНДЕР",36,0xff09aac4);title.setTypeface(din,Typeface.BOLD);place(stage,title,80,10,734,48);
        TextView add=text("+",57,0xffc7ff8b);add.setContentDescription("Добавить фразу");place(stage,add,12,0,60,65);add.setOnClickListener(v->{if(phrases.size()<LIMIT)edit(-1);else Toast.makeText(activity,"Лимит: 24 фразы",Toast.LENGTH_SHORT).show();});
        TextView close=text("×",57,Color.WHITE);close.setContentDescription("Закрыть биндер");place(stage,close,834,0,58,58);close.setOnClickListener(v->close());
        ScrollView scroll=new ScrollView(activity);scroll.setFillViewport(false);scroll.setVerticalScrollBarEnabled(false);rows=new LinearLayout(activity);rows.setOrientation(LinearLayout.VERTICAL);scroll.addView(rows);place(stage,scroll,28,71,838,330);
        TextView left=text("* Используйте свайп влево чтобы удалить",14,Color.WHITE);left.setGravity(Gravity.CENTER_VERTICAL|Gravity.LEFT);place(stage,left,20,407,422,34);
        TextView right=text("* Используйте свайп вправо чтобы выделить цветом",14,Color.WHITE);right.setGravity(Gravity.CENTER_VERTICAL|Gravity.RIGHT);place(stage,right,442,407,432,34);
        window.setContentView(root);window.setOnDismissListener(d->{if(child!=null){child.dismiss();child=null;}window=null;});
        Window w=window.getWindow();w.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));w.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);w.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE);w.getDecorView().setSystemUiVisibility(5894);window.show();w.setLayout(-1,-1);w.clearFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE);w.getDecorView().setSystemUiVisibility(5894);refresh();
    }
    private void refresh(){if(rows==null)return;rows.removeAllViews();LinearLayout row=null;for(int i=0;i<phrases.size();i++){final int index=i;if(i%3==0){row=new LinearLayout(activity);row.setOrientation(LinearLayout.HORIZONTAL);rows.addView(row,new LinearLayout.LayoutParams(-1,p(68)));}TextView chip=text(phrases.get(i),14,Color.WHITE);chip.setGravity(Gravity.CENTER_VERTICAL|Gravity.LEFT);chip.setPadding(p(18),0,p(12),0);chip.setSingleLine(true);chip.setEllipsize(TextUtils.TruncateAt.END);chip.setBackground(new Bubble(colors.get(i)));LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(p(252),p(53));lp.rightMargin=p(39);row.addView(chip,lp);chip.setOnClickListener(v->execute(index));chip.setOnLongClickListener(v->{edit(index);return true;});
        chip.setOnTouchListener(new View.OnTouchListener(){
            float startX,startY; boolean horizontal,longPress;
            final Runnable editTask=()->{longPress=true;chip.performLongClick();};
            public boolean onTouch(View v,MotionEvent e){switch(e.getActionMasked()){
                case MotionEvent.ACTION_DOWN:startX=e.getRawX();startY=e.getRawY();horizontal=false;longPress=false;chip.postDelayed(editTask,android.view.ViewConfiguration.getLongPressTimeout());return true;
                case MotionEvent.ACTION_MOVE:float dx=e.getRawX()-startX,dy=e.getRawY()-startY;if(Math.abs(dx)>p(12)||Math.abs(dy)>p(12))chip.removeCallbacks(editTask);if(Math.abs(dx)>p(15)&&Math.abs(dx)>Math.abs(dy)){horizontal=true;v.getParent().requestDisallowInterceptTouchEvent(true);}return true;
                case MotionEvent.ACTION_UP:chip.removeCallbacks(editTask);v.getParent().requestDisallowInterceptTouchEvent(false);float delta=e.getRawX()-startX;if(longPress)return true;if(horizontal&&Math.abs(delta)>p(42)){if(delta<0){phrases.remove(index);colors.remove(index);save();refresh();}else color(index);}else if(!horizontal&&Math.abs(e.getRawY()-startY)<p(12))chip.performClick();return true;
                case MotionEvent.ACTION_CANCEL:chip.removeCallbacks(editTask);v.getParent().requestDisallowInterceptTouchEvent(false);return true;
            }return true;}
        });}}
    private final class Bubble extends Drawable{final Paint paint=new Paint(3);final int color;Bubble(int color){this.color=color;}public void draw(Canvas c){Rect b=getBounds();float h=b.height(),w=b.width();paint.setColor(color);Path path=new Path();path.moveTo(0,h);path.cubicTo(h*.25f,h*.8f,h*.12f,h*.4f,h*.36f,h*.18f);path.quadTo(h*.55f,0,h*.8f,0);path.lineTo(w-h*.5f,0);path.arcTo(w-h,0,w,h,-90,180,false);path.lineTo(0,h);path.close();c.drawPath(path,paint);}public void setAlpha(int a){paint.setAlpha(a);}public void setColorFilter(ColorFilter f){paint.setColorFilter(f);}public int getOpacity(){return PixelFormat.TRANSLUCENT;}}
    private Dialog sub(FrameLayout content,int w,int h){if(child!=null)child.dismiss();Dialog d=new Dialog(activity);child=d;d.requestWindowFeature(Window.FEATURE_NO_TITLE);d.setContentView(content);d.setOnDismissListener(x->{if(child==d)child=null;});d.getWindow().setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));d.show();d.getWindow().setLayout(p(w),p(h));d.getWindow().getDecorView().setSystemUiVisibility(5894);return d;}
    private void edit(int index){FrameLayout form=new FrameLayout(activity);form.setBackgroundColor(0xffb7b7b7);TextView hint=text("Вы можете отправлять сразу несколько сообщений.\nИспользуйте ; для разделения",16,0xff171717);hint.setTypeface(Typeface.DEFAULT);place(form,hint,12,3,422,62);EditText input=new EditText(activity);input.setTypeface(font);input.setTextSize(TypedValue.COMPLEX_UNIT_PX,p(18));input.setTextColor(Color.WHITE);input.setHintTextColor(0xffbbbbbb);input.setHint("Ваш текст...");input.setBackground(bg(0xff565656,25));input.setPadding(p(24),0,p(24),0);input.setSingleLine(true);input.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);input.setFilters(new InputFilter[]{new InputFilter.LengthFilter(720)});if(index>=0)input.setText(phrases.get(index));place(form,input,10,67,426,82);TextView done=text("ГОТОВО",17,Color.WHITE);done.setBackground(bg(0xffffc000,3));place(form,done,161,159,124,45);Dialog d=sub(form,446,210);d.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE|WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);done.setOnClickListener(v->{String value=input.getText().toString().trim();if(value.isEmpty())return;for(String part:value.split(";")){if(part.trim().getBytes(java.nio.charset.Charset.forName("windows-1251")).length>144){input.setError("Не более 144 символов в одном сообщении");return;}}if(index<0){if(phrases.size()>=LIMIT)return;phrases.add(value);colors.add(DEFAULT_COLOR);}else phrases.set(index,value);save();d.dismiss();refresh();});}
    private void color(int index){FrameLayout form=new FrameLayout(activity);ColorWheel wheel=new ColorWheel(colors.get(index));place(form,wheel,0,0,356,356);TextView yes=text("ВЫБРАТЬ",17,Color.WHITE);yes.setBackground(bg(0xffffc000,3));place(form,yes,35,371,139,47);TextView no=text("ОТМЕНА",17,Color.WHITE);no.setBackground(bg(0xff125a76,3));place(form,no,218,371,139,47);Dialog d=sub(form,360,422);WindowManager.LayoutParams lp=d.getWindow().getAttributes();lp.gravity=Gravity.RIGHT|Gravity.CENTER_VERTICAL;lp.x=p(6);d.getWindow().setAttributes(lp);yes.setOnClickListener(v->{colors.set(index,wheel.selected);save();d.dismiss();refresh();});no.setOnClickListener(v->d.dismiss());}
    private final class ColorWheel extends View{final Paint paint=new Paint(3);int selected;float angle,sat;ColorWheel(int value){super(activity);selected=value;float[] hsv=new float[3];Color.colorToHSV(value,hsv);angle=hsv[0];sat=hsv[1];}protected void onDraw(Canvas c){float r=Math.min(getWidth(),getHeight())*.5f,x=getWidth()*.5f,y=getHeight()*.5f;Shader hues=new SweepGradient(x,y,new int[]{Color.RED,Color.YELLOW,Color.GREEN,Color.CYAN,Color.BLUE,Color.MAGENTA,Color.RED},null);paint.setShader(new ComposeShader(hues,new RadialGradient(x,y,r,Color.WHITE,0x00ffffff,Shader.TileMode.CLAMP),PorterDuff.Mode.SRC_OVER));c.drawCircle(x,y,r,paint);paint.setShader(null);float a=(float)Math.toRadians(angle);float px=x+(float)Math.cos(a)*sat*(r-p(10)),py=y+(float)Math.sin(a)*sat*(r-p(10));paint.setColor(0xff777777);c.drawCircle(px,py,p(12),paint);paint.setColor(Color.WHITE);c.drawCircle(px,py,p(10),paint);}public boolean onTouchEvent(MotionEvent e){float x=e.getX()-getWidth()*.5f,y=e.getY()-getHeight()*.5f;angle=(float)((Math.toDegrees(Math.atan2(y,x))+360)%360);sat=Math.min(1,(float)Math.hypot(x,y)/(Math.min(getWidth(),getHeight())*.5f));selected=Color.HSVToColor(new float[]{angle,sat,1});invalidate();return true;}}
    private void execute(int index){String phrase=phrases.get(index);close();handler.removeCallbacksAndMessages(null);int delay=0;for(String part:phrase.split(";")){String line=part.trim();if(line.isEmpty())continue;if(line.getBytes(java.nio.charset.Charset.forName("windows-1251")).length>144)continue;handler.postDelayed(()->{if(!activity.isFinishing())sender.send(line);},delay);delay+=1600;}}
    void close(){if(child!=null){child.dismiss();child=null;}if(window!=null)window.dismiss();}
    void reset(){close();handler.removeCallbacksAndMessages(null);}
}
