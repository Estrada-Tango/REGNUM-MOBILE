package com.multirium.mobile.launcher.util;

import android.content.Context;
import android.content.SharedPreferences;

/** Display-only snapshot for HUD. Never used to determine the connection endpoint. */
public final class SelectedGameServer {
    public final String name, color, bonus;

    private SelectedGameServer(String name, String color, String bonus) {
        this.name = name;
        this.color = color;
        this.bonus = bonus;
    }

    private static String value(SharedPreferences prefs, String key) {
        String s = prefs.getString(key, "");
        return s == null ? "" : s.trim();
    }

    public static SelectedGameServer read(Context context) {
        SharedPreferences prefs = context.getSharedPreferences("server_prefs", Context.MODE_PRIVATE);
        String name = value(prefs, "serverName");
        return new SelectedGameServer(name.isEmpty() ? "AXIOM" : name,
                value(prefs, "serverColor"), value(prefs, "bonusLabel"));
    }
}
