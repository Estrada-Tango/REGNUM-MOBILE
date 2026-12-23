package com.multirium.mobile.gui.network;
import android.os.SystemClock;
import android.view.LayoutInflater;
import android.widget.FrameLayout;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
import java.util.ArrayList;
final class VehicleRadialGui implements ServerGuiManager.Screen, VehicleRadialView.Listener {
 private final Samp activity; private final FrameLayout root; private final ServerGuiManager manager;
 private VehicleRadialView view; private int session,vehicle,seq; private long lastRequest,lastAction;
 VehicleRadialGui(Samp a,FrameLayout r,ServerGuiManager m){activity=a;root=r;manager=m;}
 void request(){long now=SystemClock.uptimeMillis();if(view!=null||now-lastRequest<500)return;lastRequest=now;send(-2,0,0,0);}
 public void show(JSONObject d){int t=d.optInt("session"),v=d.optInt("vehicle");if(t<=0||v<=0)return;if(view!=null&&t==session&&v==vehicle){update(d);return;}reset();session=t;vehicle=v;view=(VehicleRadialView)LayoutInflater.from(activity).inflate(R.layout.lr_vehicle_radial_menu,root,false);view.setListener(this);root.addView(view,new FrameLayout.LayoutParams(-1,-1));view.open();view.bringToFront();view.requestFocus();update(d);}
 public void update(JSONObject d){if(view==null||d.optInt("session")!=session||d.optInt("vehicle")!=vehicle)return;int mask=d.optInt("active");ArrayList<Integer> ids=new ArrayList<>();for(int i=0;i<23;i++)if((mask&(1<<i))!=0)ids.add(i);view.setAvailableMask(d.optInt("available"));view.setActiveItems(ids);}
 public void close(JSONObject d){if(view!=null&&(!d.has("session")||d.optInt("session")==session))reset();}
 private void send(int a,int t,int v,int s){try{JSONObject d=new JSONObject();d.put("action",a);d.put("session",t);d.put("vehicle",v);d.put("seq",s);manager.send(ServerGuiManager.VEHICLE_RADIAL,d);}catch(Exception ignored){}}
 public void onItemSelected(int id){if(view==null||id<0||id>22)return;long now=SystemClock.uptimeMillis();if(now-lastAction<350)return;lastAction=now;send(id,session,vehicle,++seq);}
 public void onClosed(){if(view!=null){send(-1,session,vehicle,++seq);reset();}}
 boolean back(){return view!=null&&view.back();}
 public void reset(){if(view!=null){view.setListener(null);root.removeView(view);view=null;}session=vehicle=seq=0;lastAction=0;}
}
