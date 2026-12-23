package com.multirium.mobile.gui.network;

import android.os.Handler;
import android.os.Looper;
import android.view.LayoutInflater;
import android.widget.FrameLayout;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;

/** GUI 52: server-owned progress, one packet per physical press. */
final class OilGameGui implements ServerGuiManager.Screen, OilGameView.Listener {
    private final Samp activity;
    private final FrameLayout root;
    private final ServerGuiManager manager;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private OilGameView view;
    private int session, sequence;
    private final Runnable finish = this::reset;
    private boolean closing;
    private final Runnable cancelTimeout=()->reset();
    OilGameGui(Samp activity,FrameLayout root,ServerGuiManager manager){this.activity=activity;this.root=root;this.manager=manager;}
    @Override public void show(JSONObject data){
        int token=data.optInt("session",0); if(token<=0)return;
        if(view!=null && token==session){update(data);return;}
        reset(); session=token;
        view=(OilGameView)LayoutInflater.from(activity).inflate(R.layout.lr51_oil_game,root,false);
        view.setListener(this); root.addView(view,new FrameLayout.LayoutParams(-1,-1)); view.bringToFront(); view.requestFocus();
        update(data);
    }
    @Override public void update(JSONObject data){
        if(view!=null && data.optInt("session",0)==session) view.progress(data.optInt("water"),data.optInt("oil"));
    }
    private void send(int action,int mask){
        try{JSONObject data=new JSONObject(); data.put("session",session);data.put("action",action);data.put("mask",mask);data.put("press",action==0?mask:0);data.put("seq",++sequence);manager.send(ServerGuiManager.OIL_GAME,data);}catch(Exception ignored){}
    }
    @Override public void input(int mask){if(view!=null&&!closing&&(mask==1||mask==2))send(0,mask);}
    @Override public void cancel(){if(view==null||closing)return;closing=true;send(1,0);handler.postDelayed(cancelTimeout,4000);}
    @Override public void close(JSONObject data){if(view==null || (data.has("session") && data.optInt("session")!=session))return;
        if(data.optInt("complete")==1){closing=true;handler.removeCallbacks(cancelTimeout);view.completed();handler.removeCallbacks(finish);handler.postDelayed(finish,300);}else reset();}
    @Override public void reset(){handler.removeCallbacks(cancelTimeout);handler.removeCallbacks(finish);if(view!=null){view.setListener(null);root.removeView(view);view=null;}session=sequence=0;closing=false;}
}
