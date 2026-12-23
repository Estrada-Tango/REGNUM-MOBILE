package com.multirium.mobile.gui.hud;

import android.content.Context;
import java.util.Locale;

/** Reads renderer measurements only. Never substitutes display refresh rate for FPS. */
public final class HudPerformance {
    private HudPerformance() {}
    private static native float[] nativeRead();
    private static native float[] nativeReadDebug();
    public static float[] debugSnapshot() {
        try { float[] v = nativeReadDebug(); if (v != null && v.length == 8) return v; }
        catch (UnsatisfiedLinkError ignored) {}
        float[] v = new float[8]; java.util.Arrays.fill(v, Float.NaN); return v;
    }
    public static String buildVersion(Context c) {
        try { String v = c.getPackageManager().getPackageInfo(c.getPackageName(), 0).versionName; return v == null || v.isEmpty() ? "—" : v.replaceFirst("^[vV]", ""); }
        catch (android.content.pm.PackageManager.NameNotFoundException e) { return "—"; }
    }
    public static String architecture() { return android.os.Process.is64Bit() ? "x64" : "x32"; }
    public static String buildType(Context c) { return (c.getApplicationInfo().flags & android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE) != 0 ? "DEBUG" : "RELEASE"; }
    static String number(float v) { return valid(v) ? String.format(Locale.US, "%.0f", v) : "—"; }
    static String coordinate(float v) { return Float.isNaN(v) || Float.isInfinite(v) ? "—" : String.format(Locale.US, "%.2f", v); }
    static float[] read() {
        try {
            float[] v = nativeRead();
            if (v != null && v.length == 4) return v;
        } catch (UnsatisfiedLinkError ignored) { /* native module not connected yet */ }
        return new float[] {-1f, -1f, -1f, -1f};
    }
    static String fps(float v) { return valid(v) ? String.format(Locale.US, "%.0f", v) : "—"; }
    static String ms(float v) { return valid(v) ? String.format(Locale.US, "%.2f", v) : "—"; }
    private static boolean valid(float v) { return !Float.isNaN(v) && !Float.isInfinite(v) && v >= 0; }
    static String version(Context context) {
        try {
            String v = context.getPackageManager().getPackageInfo(context.getPackageName(), 0).versionName;
            return v == null || v.isEmpty() ? "" : "     v" + v.replaceFirst("^[vV]", "");
        } catch (android.content.pm.PackageManager.NameNotFoundException e) { return ""; }
    }
}
