package com.multirium.mobile.gui.util;

import android.content.Context;
import android.content.SharedPreferences;
import android.view.View;
import com.multirium.mobile.core.Samp;

/** Client UI preferences, independent of graphics and server data. */
public final class InterfaceStyle {
    private InterfaceStyle() {}
    public static final int NEW = 0, OLD = 1, MIN_SCALE = 70, MAX_SCALE = 130;
    private static SharedPreferences prefs(Context context) {
        return context.getSharedPreferences("lr_settings_ui", Context.MODE_PRIVATE);
    }
    private static String key(boolean hud, String property) {
        return "general." + (hud ? "hud." : "speedometer.") + property;
    }
    public static int version(Context context, boolean hud) {
        return prefs(context).getInt(key(hud, "version"), NEW) == OLD ? OLD : NEW;
    }
    public static int scale(Context context, boolean hud) {
        return Math.max(MIN_SCALE, Math.min(MAX_SCALE, prefs(context).getInt(key(hud, "scale"), 100)));
    }
    public static void apply(Context context, boolean hud, int version, int scale) {
        prefs(context).edit().putInt(key(hud, "version"), version == OLD ? OLD : NEW)
                .putInt(key(hud, "scale"), Math.max(MIN_SCALE, Math.min(MAX_SCALE, scale))).apply();
        refresh();
    }
    public static void reset(Context context) {
        prefs(context).edit().remove(key(true, "version")).remove(key(false, "version"))
                .remove(key(true, "scale")).remove(key(false, "scale")).apply();
        refresh();
    }
    private static void refresh() {
        Samp samp = Samp.getInstance();
        if (samp == null || samp.isDestroyed()) return;
        samp.runOnUiThread(() -> {
            if (samp.mHudManager != null) samp.mHudManager.applyInterfaceStyle();
            if (samp.mSpeedometr != null) samp.mSpeedometr.applyInterfaceStyle();
        });
    }
    public static void scalePanel(View panel, int percent, boolean hud) {
        // Pivot is updated after layout (also handles orientation/size changes).
        panel.setPivotX(hud ? 0f : panel.getWidth() / 2f);
        panel.setPivotY(hud ? 0f : panel.getHeight());
        panel.setScaleX(percent / 100f);
        panel.setScaleY(percent / 100f);
    }
}
