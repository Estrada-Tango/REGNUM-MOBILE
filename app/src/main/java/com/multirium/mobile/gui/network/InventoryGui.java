package com.multirium.mobile.gui.network;
import android.os.SystemClock;
import android.view.LayoutInflater;
import android.widget.FrameLayout;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
final class InventoryGui implements ServerGuiManager.Screen, InventoryView.Listener {
 private final Samp activity; private final FrameLayout root; private final ServerGuiManager manager;
 private InventoryView view; private int session, rev; private long lastRequest,lastAction;
 InventoryGui(Samp a,FrameLayout r,ServerGuiManager m){activity=a;root=r;manager=m;}
 void request(){if(view!=null){back();return;}long now=SystemClock.uptimeMillis();if(now-lastRequest<500)return;lastRequest=now;send(-2,-1,-1,0);}
 public void show(JSONObject d){int t=d.optInt("session");if(t<=0)return;if(view==null||session!=t){reset();session=t;view=(InventoryView)LayoutInflater.from(activity).inflate(R.layout.axiom_inventory,root,false);view.setListener(this);root.addView(view,new FrameLayout.LayoutParams(-1,-1));view.bringToFront();view.requestFocus();}update(d);}
 public void update(JSONObject d){if(view==null||d.optInt("session")!=session||d.optInt("rev")<rev)return;if(view.snapshot(d))rev=d.optInt("rev");}
 public void close(JSONObject d){if(!d.has("session")||d.optInt("session")==session)reset();}
 private void send(int action,int slot,int dest,int count){try{JSONObject d=new JSONObject();d.put("action",action);d.put("session",session);d.put("rev",rev);d.put("slot",slot);d.put("dest",dest);d.put("amount",count);manager.send(ServerGuiManager.INVENTORY,d);}catch(Exception ignored){}}
 public void action(int action,int slot,int dest,int count){if(view==null)return;long now=SystemClock.uptimeMillis();if(now-lastAction<250)return;lastAction=now;send(action,slot,dest,count);}
 public void closeRequested(){if(view!=null){send(-1,-1,-1,0);reset();}}
 boolean back(){if(view==null)return false;if(!view.dismissModal())closeRequested();return true;}
 public void reset(){if(view!=null){view.setListener(null);root.removeView(view);view=null;}session=rev=0;lastAction=0;}
}
