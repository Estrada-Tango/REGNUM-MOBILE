package com.multirium.mobile.gui.chat;

import android.content.SharedPreferences;

/** Normalized game viewport placement, shared by the editor and the live chat. */
public final class ChatPlacement {
    public static final float DEFAULT_X = .28f, DEFAULT_Y = .054f, DEFAULT_WIDTH = .52f;
    public static final int DEFAULT_HEIGHT = 40;
    public static final float LEFT_LIMIT = .22f, RIGHT_LIMIT = .86f;
    public static final float TOP_LIMIT = .012f, BOTTOM_LIMIT = .50f;
    public static final float MIN_WIDTH = .25f, MAX_WIDTH = RIGHT_LIMIT - LEFT_LIMIT;
    // Custom keyboard field starts no lower than 36.5% of the viewport.
    public static final float KEYBOARD_CHAT_BOTTOM = .356f;
    public static final int MIN_HEIGHT = 20, MAX_HEIGHT = 60;
    public final float x, y, width;
    public final int height;

    public ChatPlacement(float x, float y, float width, int height) {
        this.width = clamp(width, MIN_WIDTH, MAX_WIDTH, DEFAULT_WIDTH);
        this.height = Math.max(MIN_HEIGHT, Math.min(MAX_HEIGHT, height));
        this.x = clamp(x, LEFT_LIMIT, RIGHT_LIMIT - this.width, DEFAULT_X);
        this.y = clamp(y, TOP_LIMIT, BOTTOM_LIMIT - heightFraction(this.height), DEFAULT_Y);
    }
    private static float clamp(float value, float min, float max, float fallback) {
        if (Float.isNaN(value) || Float.isInfinite(value)) value = fallback;
        return Math.max(min, Math.min(max, value));
    }
    public static float heightFraction(int height) { return .244f * height / 40f; }
    public float keyboardHeightFraction() {
        return Math.min(heightFraction(height), KEYBOARD_CHAT_BOTTOM - TOP_LIMIT);
    }
    public float keyboardY() {
        return Math.min(y, KEYBOARD_CHAT_BOTTOM - keyboardHeightFraction());
    }
    public static int heightFromFraction(float fraction) { return Math.round(fraction * 40f / .244f); }
    public static ChatPlacement defaults() { return new ChatPlacement(DEFAULT_X, DEFAULT_Y, DEFAULT_WIDTH, DEFAULT_HEIGHT); }
    public static ChatPlacement read(SharedPreferences prefs) {
        return new ChatPlacement(prefs.getFloat("chat.x", DEFAULT_X), prefs.getFloat("chat.y", DEFAULT_Y),
                prefs.getFloat("chat.width", DEFAULT_WIDTH), prefs.getInt("chat.height", DEFAULT_HEIGHT));
    }
    public void save(SharedPreferences prefs) {
        prefs.edit().putFloat("chat.x", x).putFloat("chat.y", y).putFloat("chat.width", width)
                .putInt("chat.height", height).apply();
    }
    public boolean sameAs(ChatPlacement other) {
        return Math.abs(x-other.x)<.0001f && Math.abs(y-other.y)<.0001f &&
                Math.abs(width-other.width)<.0001f && height==other.height;
    }
}
