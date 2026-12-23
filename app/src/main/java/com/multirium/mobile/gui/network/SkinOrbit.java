package com.multirium.mobile.gui.network;

/** Auth preview only; unwrapped angle preserves direction across 360 degrees. */
final class SkinOrbit {
    private double target=35, eased=35, velocity;
    private long lastInput;
    private boolean dragging;
    void begin(long now){dragging=true;velocity=0;lastInput=now;}
    void drag(double degrees,double speed,long now){target+=degrees;velocity=.65*velocity+.35*Math.max(-180,Math.min(180,speed));lastInput=now;}
    void end(long now,boolean cancel){dragging=false;if(cancel||now-lastInput>120)velocity=0;lastInput=now;}
    void suspend(long now){dragging=false;velocity=0;lastInput=now;}
    void advance(double dt,long now){
        dt=Math.max(0,Math.min(dt,.10));
        if(!dragging){if(Math.abs(velocity)>1){double decay=Math.exp(-dt/.23);target+=velocity*.23*(1-decay);velocity*=decay;}else{velocity=0;if(now-lastInput>=1800)target+=12*dt;}}
        eased+=(target-eased)*(1-Math.exp(-dt/.08));
    }
    int nextFrame(int shown){double d=eased-shown;return Math.abs(d)<1.5?shown:shown+(int)Math.round(Math.max(-12,Math.min(12,d)));}
    static int wrapped(int a){return Math.floorMod(a,360);}
}
