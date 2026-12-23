package com.multirium.mobile.gui.network;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.graphics.drawable.Drawable;
import android.view.View;
import android.view.ViewGroup;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;

/** HUD-only overlay: shares the visibility of both old and new HUDs. No focus or touches. */
final class WorldStatusGui implements ServerGuiManager.Screen {
    private final Samp activity;
    private StatusView overlay;
    private boolean zone;
    private int gps, distance;
    private String destination = "";
    WorldStatusGui(Samp activity) { this.activity = activity; }
    @Override public void show(JSONObject data) { update(data); }
    @Override public void update(JSONObject data) {
        zone = data.optInt("zone", 0) == 1;
        gps = Math.max(0, data.optInt("gps", 0));
        distance = Math.max(0, data.optInt("distance", 0));
        destination = data.optString("name", "");
        if ("Station".equals(destination)) destination = "Вокзал";
        else if ("Last position".equals(destination)) destination = "Место выхода";
        if (destination.length() > 48) destination = destination.substring(0, 48);
        if (activity.mHudManager == null || activity.mHudManager.viewGroup == null) return;
        if (overlay == null && (zone || gps != 0)) {
            ViewGroup hud = activity.mHudManager.viewGroup;
            overlay = new StatusView(activity);
            hud.addView(overlay, new androidx.constraintlayout.widget.ConstraintLayout.LayoutParams(-1, -1));
        }
        if (overlay != null) {
            overlay.setVisibility(zone || gps != 0 ? View.VISIBLE : View.GONE);
            overlay.invalidate();
        }
    }
    @Override public void close(JSONObject data) { reset(); }
    @Override public void reset() {
        zone = false; gps = 0; distance = 0; destination = "";
        if (overlay != null) {
            if (overlay.getParent() instanceof ViewGroup) ((ViewGroup) overlay.getParent()).removeView(overlay);
            overlay = null;
        }
    }
    private final class StatusView extends View {
        private final Drawable green, pin;
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        StatusView(Context ctx) {
            super(ctx);
            green = ctx.getDrawable(R.drawable.lr47_green_zone);
            pin = ctx.getDrawable(R.drawable.lr47_gps);
            setFocusable(false); setClickable(false); setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
            paint.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
            paint.setColor(Color.WHITE);
        }
        @Override protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            // Reference screenshot 1822 x 800. Uniform scaling by height, anchored left.
            float s = Math.min(getWidth() / 800f, getHeight() / 800f);
            if (s <= 0) return;
            canvas.save();
            canvas.scale(s, s);
            float x = 18, y = 434;
            if (zone) {
                drawBadge(canvas, green, x, y, "ЗЕЛЁНАЯ", "ЗОНА");
                y += 82;
            }
            if (gps != 0) {
                String label = destination.isEmpty() ? "GPS" : destination;
                String range = distance >= 1000 ? String.format(java.util.Locale.US, "%.1f км", distance / 1000f) : distance + " м";
                drawBadge(canvas, pin, x, y, label, range);
            }
            canvas.restore();
        }
        private void drawBadge(Canvas c, Drawable icon, float x, float y, String line1, String line2) {
            if (icon != null) { icon.setBounds((int)x, (int)y, (int)x+281, (int)y+82); icon.draw(c); }
            paint.setTextSize(23);
            paint.setShadowLayer(2f, 1f, 1f, 0xC0000000);
            // Keep long custom names within the badge.
            String title = android.text.TextUtils.ellipsize(line1, new android.text.TextPaint(paint), 185f, android.text.TextUtils.TruncateAt.END).toString();
            c.drawText(title, x+86, y+35, paint);
            c.drawText(line2, x+86, y+59, paint);
            paint.clearShadowLayer();
        }
    }
}
