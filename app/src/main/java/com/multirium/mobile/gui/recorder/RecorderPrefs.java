package com.multirium.mobile.gui.recorder;
import android.content.Context;
import android.content.SharedPreferences;
public final class RecorderPrefs {
    private RecorderPrefs() {}
    public static SharedPreferences get(Context c) { return c.getSharedPreferences("axiom_recorder_v52", Context.MODE_PRIVATE); }
    public static boolean enabled(Context c) { return get(c).getBoolean("enabled",false); }
    public static int quality(Context c) { return Math.max(50,Math.min(100,get(c).getInt("quality",75))); }
    public static int resolution(Context c) { return Math.max(50,Math.min(100,get(c).getInt("resolution",100))); }
    public static int seconds(Context c) { return Math.max(30,Math.min(300,get(c).getInt("duration",60))); }
}
