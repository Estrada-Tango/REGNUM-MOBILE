package com.multirium.mobile.gui.hud;
import android.content.Context;
import android.graphics.*;
import android.graphics.drawable.Drawable;
import android.text.TextPaint;
import android.text.TextUtils;
import android.util.AttributeSet;
import android.view.View;
import androidx.core.content.res.ResourcesCompat;
import com.multirium.mobile.R;
import java.util.Locale;

/** Server logo layout reconstructed from the donor Flutter overlay (108 design units). */
public final class ServerBrandView extends View {
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final TextPaint text = new TextPaint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    private final Typeface brandFont, clockFont;
    private Drawable logo;
    private int color = 0xffffd445;
    private String name = "AXIOM", bonus = "", time = "";
    public ServerBrandView(Context context, AttributeSet attrs) {
        super(context, attrs);
        Typeface din = ResourcesCompat.getFont(context, R.font.din_pro_bold);
        brandFont = android.os.Build.VERSION.SDK_INT >= 28 ? Typeface.create(din, 900, true) : Typeface.create(din, Typeface.BOLD_ITALIC);
        Typeface visby = ResourcesCompat.getFont(context, R.font.visby_round_cf_extra_bold);
        clockFont = android.os.Build.VERSION.SDK_INT >= 28 ? Typeface.create(visby, 800, false) : visby;
        setLogo(R.drawable.lr_game_hud_overlays_server_logo);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }
    public void setLogo(int resource) {
        Drawable d = ResourcesCompat.getDrawable(getResources(), resource, getContext().getTheme());
        if (d != null) { logo = d.mutate(); logo.setTint(color); invalidate(); }
    }
    public void setServer(String name, int color, String bonus) {
        this.name = name == null || name.trim().isEmpty() ? "AXIOM" : name.trim().toUpperCase(Locale.ROOT);
        this.color = color;
        this.bonus = bonus == null ? "" : bonus.trim();
        if (logo != null) logo.setTint(color);
        invalidate();
    }
    public void setTime(String time) { if (!this.time.equals(time)) { this.time = time; invalidate(); } }
    public int getServerColor() { return color; }
    public String getServerName() { return name; }
    private final Rect glyphBounds = new Rect();
    private void style(Typeface font, float size, int tint, float shadow) {
        text.setTypeface(font);
        text.setTextSkewX(0f); // Italic is requested from the original font family.
        text.setTextSize(size);
        text.setColor(tint);
        text.clearShadowLayer();
        if (shadow > 0) text.setShadowLayer(shadow, 0f, 0f, Color.BLACK);
    }
    private void drawCenteredY(Canvas canvas, String value, float x, float top, float height) {
        if (value.isEmpty()) return;
        text.getTextBounds(value, 0, value.length(), glyphBounds);
        canvas.drawText(value, x, top + height / 2f - (glyphBounds.top + glyphBounds.bottom) / 2f, text);
    }
    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        if (getHeight() <= 0 || getWidth() <= 0) return;
        // Original logo: 108; gradient starts at 90, top 27, height 54.
        // Scale all design units together to fit the existing HUD anchor.
        final float scale = getHeight() / 108f;
        final float width = getWidth() / scale;
        final float left = 108f, badgeGap = 10.8f, padding = 7.2f;
        canvas.save(); canvas.scale(scale, scale);
        style(brandFont, 36f, Color.WHITE, 0f);
        String badge = TextUtils.ellipsize(bonus, text, Math.max(0f, Math.min(105f, width-left-100f)), TextUtils.TruncateAt.END).toString();
        float badgeWidth = badge.isEmpty() ? 0f : text.measureText(badge) + 2f * padding;
        float badgeSpace = badgeWidth > 0 ? badgeGap + badgeWidth : 0f;
        style(brandFont, 32.4f, color, 2f);
        String label = TextUtils.ellipsize(name, text, Math.max(0f, width-left-badgeSpace-padding-2f), TextUtils.TruncateAt.END).toString();
        float nameWidth = text.measureText(label) + padding;
        float badgeX = left + nameWidth + badgeGap;
        style(clockFont, 21.6f, Color.WHITE, 1f);
        String clock = TextUtils.ellipsize(time, text, Math.max(0f, width-left-2f), TextUtils.TruncateAt.END).toString();
        float right = Math.min(width, left + Math.max(text.measureText(clock), nameWidth + badgeSpace));
        if (right > 90f) {
            fill.setColor(Color.WHITE);
            fill.setShader(new LinearGradient(90f, 0f, right, 0f,
                    new int[]{0xaa000000, 0x00062b2e}, new float[]{0.36f, 1f}, Shader.TileMode.CLAMP));
            canvas.drawRect(90f, 27f, right, 81f, fill);
            fill.setShader(null);
        }
        fill.setColor(0xff001421);
        canvas.drawCircle(54f, 54.9f, 46.8f, fill);
        if (logo != null) { logo.setBounds(0, 0, 108, 108); logo.draw(canvas); }
        style(brandFont, 32.4f, color, 2f);
        drawCenteredY(canvas, label, left, 27f, 54f);
        if (!badge.isEmpty()) {
            fill.setColor(0xff33b5e5);
            canvas.drawRoundRect(badgeX, 5.4f, badgeX + badgeWidth, 48.6f, 3f, 3f, fill);
            style(brandFont, 36f, Color.WHITE, 0f);
            drawCenteredY(canvas, badge, badgeX + (badgeWidth-text.measureText(badge))/2f, 5.4f, 43.2f);
        }
        style(clockFont, 21.6f, Color.WHITE, 1f);
        drawCenteredY(canvas, clock, left, 81f, 27f);
        text.clearShadowLayer(); canvas.restore();
    }
}
