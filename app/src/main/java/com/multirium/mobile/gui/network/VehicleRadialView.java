package com.multirium.mobile.gui.network;
import android.content.Context; import android.graphics.*; import android.util.AttributeSet; import android.view.*; import java.util.*;
/** Reconstructed vehicle radial UI. Game actions are delegated; no automatic server commands. */
public class VehicleRadialView extends View {
 public interface Listener {void onItemSelected(int itemId); void onClosed();}
 private Listener listener; private final Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG); private final Set<Integer> active=new HashSet<>(); private final Map<String,Bitmap> images=new HashMap<>(); private int availableMask=0; private int page=-1; private int downHit=-2; private static final int[] ROOT={0,1,6,20,7,9,19,11,15};
 private static final int[][] GROUPS={{0,8},{21,2,3,4,5},{10,13,12,14},{22,16,17,18}};
 private static final String[] LABELS=new String[23],ICONS=new String[23]; static { LABELS[0]="Двери"; ICONS[0]="bonnet"; LABELS[1]="Режимы"; ICONS[1]="modes"; LABELS[6]="Сабвуфер"; ICONS[6]="music"; LABELS[20]="ABS"; ICONS[20]="abs"; LABELS[7]="Двигатель"; ICONS[7]="engine"; LABELS[9]="Лаунч контроль"; ICONS[9]="laucnh"; LABELS[19]="Припарковать"; ICONS[19]="park"; LABELS[11]="Освещение"; ICONS[11]="light"; LABELS[15]="Привод"; ICONS[15]="gear_cat"; LABELS[8]="Багажник"; ICONS[8]="trunk"; LABELS[2]="DRIFT"; ICONS[2]="mode_drift"; LABELS[3]="Комфорт"; ICONS[3]="mode_comfort"; LABELS[4]="SPORT"; ICONS[4]="mode_sport"; LABELS[5]="SPORT+"; ICONS[5]="mode_sport_plus"; LABELS[10]="Подсветка"; ICONS[10]="neon"; LABELS[13]="Дальний свет"; ICONS[13]="high_light"; LABELS[12]="Ближний свет"; ICONS[12]="headlights"; LABELS[14]="Стробоскопы"; ICONS[14]="stroboscope"; LABELS[16]="Передний привод"; ICONS[16]="gear_front"; LABELS[17]="Задний привод"; ICONS[17]="gear_rear"; LABELS[18]="Полный привод"; ICONS[18]="gear_4"; LABELS[21]="Стандарт"; ICONS[21]="modes"; LABELS[22]="Заводской"; ICONS[22]="gear_cat"; }
 public VehicleRadialView(Context c){this(c,null);} public VehicleRadialView(Context c,AttributeSet a){super(c,a);setFocusable(true);setClickable(true);int f=getResources().getIdentifier("akrobat_extra_bold","font",c.getPackageName());if(f!=0&&android.os.Build.VERSION.SDK_INT>=26)paint.setTypeface(getResources().getFont(f));else paint.setTypeface(Typeface.create("sans-serif-condensed",Typeface.BOLD));}
 public void setAvailableMask(int mask){availableMask=mask;invalidate();} public boolean back(){if(page>=0){page=-1;invalidate();return true;}if(listener!=null)listener.onClosed();return true;} public void setListener(Listener l){listener=l;} public void setActiveItems(Collection<Integer> ids){active.clear();if(ids!=null)active.addAll(ids);invalidate();} public void open(){downHit=-2;page=-1;setVisibility(VISIBLE);invalidate();} private int[] list(){return page<0?ROOT:GROUPS[page];} private float offset(int n){return n==3?30:n==5?18:0;}
 // All coordinates are in a square 720x720 design space. The screen only sets one uniform scale.
 private static final float DIAMETER_RATIO=0.668f, OUTER=360f, INNER=124f, HUB=108f;
 private static final int PANEL=0xA0000000, RING=0x66FFFFFF, DIVIDER=0x60FFFFFF, ACTIVE=0xFF7DC780;
 private float diameter(){return Math.min(getWidth(), getHeight())*DIAMETER_RATIO;}
 private Bitmap image(String name){if(!images.containsKey(name)){int id=getResources().getIdentifier("lr_vm_"+name,"drawable",getContext().getPackageName());images.put(name,id==0?null:BitmapFactory.decodeResource(getResources(),id));}return images.get(name);}
 private void icon(Canvas c,String name,float x,float y,float size,boolean on){
  Bitmap b=image(name);if(b==null)return;paint.setColor(Color.WHITE);paint.setStyle(Paint.Style.FILL);
  paint.setColorFilter(on?new PorterDuffColorFilter(ACTIVE,PorterDuff.Mode.SRC_IN):null);
  float scale=size/Math.max(b.getWidth(),b.getHeight());float w=b.getWidth()*scale,h=b.getHeight()*scale;
  c.drawBitmap(b,null,new RectF(x-w/2,y-h/2,x+w/2,y+h/2),paint);paint.setColorFilter(null);
 }
 private float px(float r,float angle){return 360+r*(float)Math.cos(Math.toRadians(angle));}
 private float py(float r,float angle){return 360+r*(float)Math.sin(Math.toRadians(angle));}
 @Override protected void onDraw(Canvas c){
  super.onDraw(c);float size=diameter(),s=size/720f;if(s<=0)return;
  c.save();c.translate((getWidth()-size)/2,(getHeight()-size)/2);c.scale(s,s);
  int[] ids=list();float step=360f/ids.length,off=offset(ids.length);
  paint.setStyle(Paint.Style.FILL);paint.setColor(PANEL);c.drawCircle(360,360,OUTER,paint);
  // Explicit translucent ring and thin, constant-width radial dividers (no wedge stretching).
  paint.setColor(DIVIDER);paint.setStrokeWidth(3f);
  for(int i=0;i<ids.length;i++){float a=off+i*step;c.drawLine(px(INNER,a),py(INNER,a),px(OUTER,a),py(OUTER,a),paint);}
  paint.setStyle(Paint.Style.STROKE);paint.setStrokeWidth(INNER-HUB);paint.setColor(RING);c.drawCircle(360,360,(INNER+HUB)/2,paint);paint.setStyle(Paint.Style.FILL);
  for(int i=0;i<ids.length;i++){
   int id=ids[i];float a=off+(i+.5f)*step,x=px(245,a),y=py(245,a);boolean on=active.contains(id); boolean available=(page<0&&(id==0||id==1||id==11||id==15)) || (availableMask & (1<<id))!=0;
   icon(c,"radial_"+ICONS[id],x,y-24,62,on);
   String label=page==0&&id==0?"Капот":LABELS[id];paint.setColor(on?ACTIVE:available?Color.WHITE:0x99FFFFFF);paint.setTextAlign(Paint.Align.CENTER);paint.setTextSize(20);
   float w=paint.measureText(label);if(w>145)paint.setTextSize(20*145/w);c.drawText(label,x,y+34,paint);
  }
  icon(c,page<0?"cross_bold":"back",360,360,page<0?82:75,false);c.restore();
 }
 // Hit testing uses exactly the same scale as drawing; touch coordinates remain circular.
 // -2: outside; -1: hub; >=0: index in current list.
 private int hit(float screenX,float screenY){float size=diameter();if(size<=0)return -2;
  float x=(screenX-getWidth()/2f)*720/size,y=(screenY-getHeight()/2f)*720/size;double r=Math.hypot(x,y);
  if(r<=INNER)return -1;if(r>OUTER)return -2;int n=list().length;float step=360f/n;
  double a=(Math.toDegrees(Math.atan2(y,x))-offset(n)+720)%360;return Math.min(n-1,(int)(a/step));
 }
 @Override public boolean onTouchEvent(MotionEvent e){switch(e.getActionMasked()){
  case MotionEvent.ACTION_DOWN: downHit=hit(e.getX(),e.getY());return true;
  case MotionEvent.ACTION_CANCEL: downHit=-2;return true;
  case MotionEvent.ACTION_UP: int h=hit(e.getX(),e.getY()),start=downHit;downHit=-2;if(h==-2||h!=start)return true;
   if(h==-1){if(page>=0){page=-1;invalidate();}else{if(listener!=null)listener.onClosed();}}
   else{int id=list()[h];if(page<0&&(id==0||id==1||id==11||id==15)){page=id==0?0:id==1?1:id==11?2:3;invalidate();}else if(listener!=null&&(availableMask&(1<<id))!=0){listener.onItemSelected(id);}}performClick();return true;
  default:return true;
 }}
 @Override public boolean performClick(){super.performClick();return true;}
}
