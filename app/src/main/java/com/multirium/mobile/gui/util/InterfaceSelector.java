package com.multirium.mobile.gui.util;

import android.app.Activity;
import android.app.Dialog;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.LayoutInflater;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.ProgressBar;
import android.widget.TextView;
import com.multirium.mobile.R;

/** Full-screen LR-style selector. Only Apply commits the local draft to InterfaceStyle. */
public final class InterfaceSelector {
    private final Activity activity;
    private final boolean hud;
    private final Dialog dialog;
    private final FrameLayout root, frame, preview;
    private final TextView counter, apply;
    private final ImageView previous, next, grip, close;
    private int version, scale, savedVersion, savedScale;
    private float aspect, baseHeightFraction, baseWidth, baseHeight;
    private View previewPanel;
    private boolean resizing;
    private int pointerId = -1, startScale;
    private float startX, startY, dragBaseW, dragBaseH;

    public static void show(Activity activity, boolean hud, View settingsRoot) {
        if (activity.isFinishing() || activity.isDestroyed()) return;
        InterfaceSelector editor = new InterfaceSelector(activity, hud);
        editor.open(settingsRoot);
    }

    private InterfaceSelector(Activity activity, boolean hud) {
        this.activity = activity; this.hud = hud;
        savedVersion = version = InterfaceStyle.version(activity, hud);
        savedScale = scale = InterfaceStyle.scale(activity, hud);
        dialog = new Dialog(activity);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        root = (FrameLayout) LayoutInflater.from(activity).inflate(R.layout.lr_interface_editor, null, false);
        frame = root.findViewById(R.id.lr_editor_frame);
        preview = root.findViewById(R.id.lr_editor_preview);
        counter = root.findViewById(R.id.lr_editor_counter);
        apply = root.findViewById(R.id.lr_editor_apply);
        previous = root.findViewById(R.id.lr_editor_previous);
        next = root.findViewById(R.id.lr_editor_next);
        grip = root.findViewById(R.id.lr_editor_grip);
        close = root.findViewById(R.id.lr_editor_close);
        grip.setRotation(hud ? 90f : 0f);
        previous.setOnClickListener(v -> select(InterfaceStyle.NEW));
        next.setOnClickListener(v -> select(InterfaceStyle.OLD));
        close.setOnClickListener(v -> dialog.dismiss());
        apply.setOnClickListener(v -> {
            if (!changed()) return;
            InterfaceStyle.apply(activity, hud, version, scale);
            savedVersion = version; savedScale = scale;
            updateControls();
        });
        grip.setOnTouchListener((v, event) -> resize(event));
        // A click is a convenient and accessible way to restore the default scale.
        grip.setOnClickListener(v -> { scale = 100; refreshGeometry(); updateControls(); });
        root.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) -> {
            if (r-l != or-ol || b-t != ob-ot) refreshGeometry();
        });
        dialog.setContentView(root);
        select(version);
    }

    private void open(View settingsRoot) {
        Window w = dialog.getWindow();
        if (w == null) return;
        int priorVisibility = settingsRoot.getVisibility();
        dialog.setOnDismissListener(d -> {
            if (!activity.isDestroyed() && settingsRoot.isAttachedToWindow())
                settingsRoot.setVisibility(priorVisibility);
        });
        dialog.setCanceledOnTouchOutside(false);
        w.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        w.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        w.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_FULLSCREEN);
        w.getDecorView().setSystemUiVisibility(activity.getWindow().getDecorView().getSystemUiVisibility());
        try {
            dialog.show();
            w.setLayout(-1, -1);
            w.clearFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_DIM_BEHIND);
            settingsRoot.setVisibility(View.GONE);
        } catch (WindowManager.BadTokenException e) {
            settingsRoot.setVisibility(priorVisibility);
        }
    }

    private boolean changed() { return version != savedVersion || scale != savedScale; }
    private void updateControls() {
        previous.setEnabled(version != InterfaceStyle.NEW);
        next.setEnabled(version != InterfaceStyle.OLD);
        previous.setAlpha(previous.isEnabled() ? 1f : .38f);
        next.setAlpha(next.isEnabled() ? 1f : .38f);
        counter.setText((version == InterfaceStyle.NEW ? "1/2" : "2/2"));
        counter.setContentDescription("Вариант " + counter.getText() + ", масштаб " + scale + "%");
        apply.setText(changed() ? "ПРИМЕНИТЬ" : "✓ ВЫБРАНО");
        apply.setEnabled(changed());
        apply.setTextColor(changed() ? Color.WHITE : 0xFFE0F3F4);
        apply.setAlpha(changed() ? 1f : .8f);
        grip.setContentDescription("Масштаб " + scale + "%. Перетащите угол. Нажатие: 100%");
        if (resizing) counter.setText(scale + "%");
    }

    private void select(int value) {
        version = value;
        boolean classic = value == InterfaceStyle.OLD;
        int layout = hud ? (classic ? R.layout.hud_old : R.layout.hud) : (classic ? R.layout.speedometer_old : R.layout.speedometer_fragment);
        int panelId = hud ? (classic ? R.id.old_hud_panel : R.id.lr_player_panel) : (classic ? R.id.old_speedometer_panel : R.id.lr_vehicle_panel);
        View root = LayoutInflater.from(activity).inflate(layout, null, false);
        View panel = root.findViewById(panelId);
        // Use the real layouts with sample values, not a screenshot or a second live JNI instance.
        if (hud && classic) {
            text(panel, R.id.old_money_value, "8.550"); text(panel, R.id.old_level_value, "LVL 1 [EXP 5/8]");
            stat(panel, R.id.old_stat_progress_0, R.id.old_stat_value_0, 100);
            stat(panel, R.id.old_stat_progress_1, R.id.old_stat_value_1, 0);
            stat(panel, R.id.old_stat_progress_2, R.id.old_stat_value_2, 29);
            radar(panel, R.id.radar_preview);
            aspect = 430f / 410f; baseHeightFraction = .5125f;
        } else if (hud) {
            text(panel, R.id.money_count, "8.550"); text(panel, R.id.lr_health_value, "100");
            text(panel, R.id.lr_armor_value, "0"); text(panel, R.id.lr_hunger_value, "29");
            radar(panel, R.id.lr_radar_preview);
            View hp = panel.findViewById(R.id.hp_progress), armor = panel.findViewById(R.id.armor_progress);
            if (hp instanceof com.airbnb.lottie.LottieAnimationView) ((com.airbnb.lottie.LottieAnimationView) hp).setProgress(1f);
            if (armor instanceof com.airbnb.lottie.LottieAnimationView) ((com.airbnb.lottie.LottieAnimationView) armor).setProgress(0f);
            aspect = 182f / 153f; baseHeightFraction = .3994778f;
        } else if (classic) {
            text(panel, R.id.old_speed_value, "0"); text(panel, R.id.old_fuel_value, "150");
            text(panel, R.id.old_health_value, "100%"); text(panel, R.id.old_odometer_value, "000000");
            ((OldSpeedArcView) panel.findViewById(R.id.old_speed_arc)).setSpeed(0);
            panel.findViewById(R.id.old_lights).setSelected(false); panel.findViewById(R.id.old_engine).setSelected(false);
            aspect = 800f / 220f; baseHeightFraction = .275f;
        } else {
            text(panel, R.id.speed, "0"); text(panel, R.id.fuelText, "150"); text(panel, R.id.healthText, "100%");
            text(panel, R.id.odometer_value, "000000"); panel.findViewById(R.id.odometer_value).setVisibility(View.VISIBLE);
            panel.findViewById(R.id.odometer_bg).setVisibility(View.VISIBLE);
            image(panel, R.id.lights, R.drawable.lr_game_speedometer_new_new_speedometer_light);
            image(panel, R.id.engineIcon, R.drawable.lr_game_speedometer_new_new_speedometer_engine);
            aspect = 286f / 106f; baseHeightFraction = .2767624f;
        }
        ((ViewGroup) panel.getParent()).removeView(panel);
        disableInput(panel);
        preview.removeAllViews();
        previewPanel = panel;
        preview.addView(panel, new FrameLayout.LayoutParams(1, 1, Gravity.TOP | Gravity.LEFT));
        panel.setPivotX(0f); panel.setPivotY(0f);
        refreshGeometry(); updateControls();
    }

    private int clamp(int value) { return Math.max(InterfaceStyle.MIN_SCALE, Math.min(InterfaceStyle.MAX_SCALE, value)); }
    private boolean resize(MotionEvent event) {
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                if (baseWidth <= 0f || baseHeight <= 0f) return false;
                pointerId = event.getPointerId(0); startScale = scale;
                startX = event.getRawX(); startY = event.getRawY();
                dragBaseW = baseWidth; dragBaseH = baseHeight;
                resizing = true; grip.setPressed(true); refreshGeometry(); updateControls();
                return true;
            case MotionEvent.ACTION_MOVE:
                // Ignore secondary fingers; absolute screen coordinates remain stable as the grip moves.
                if (!resizing || event.findPointerIndex(pointerId) != 0) return true;
                float dx = event.getRawX() - startX, dy = event.getRawY() - startY;
                // HUD fixed at top-left; speedometer fixed at bottom-center.
                float vx = hud ? dragBaseW : dragBaseW / 2f;
                float vy = hud ? dragBaseH : -dragBaseH;
                int nextScale = clamp(Math.round(startScale + 100f * (dx*vx + dy*vy) / (vx*vx + vy*vy)));
                if (scale != nextScale) { scale = nextScale; refreshGeometry(); updateControls(); }
                return true;
            case MotionEvent.ACTION_POINTER_UP:
                if (event.getPointerId(event.getActionIndex()) != pointerId) return true;
                finishResize(false); return true;
            case MotionEvent.ACTION_UP:
                boolean tap = resizing && Math.abs(event.getRawX()-startX) + Math.abs(event.getRawY()-startY) < android.view.ViewConfiguration.get(activity).getScaledTouchSlop();
                finishResize(false);
                if (tap) grip.performClick();
                return true;
            case MotionEvent.ACTION_CANCEL:
                finishResize(true); return true;
            default: return true;
        }
    }
    private void finishResize(boolean cancel) {
        if (!resizing) return;
        if (cancel) scale = startScale;
        resizing = false; pointerId = -1; grip.setPressed(false);
        refreshGeometry(); updateControls();
    }

    /** Geometry based on the same panel proportions used by the in-game XML. */
    private void refreshGeometry() {
        int sw = root.getWidth(), sh = root.getHeight();
        if (sw <= 0 || sh <= 0 || previewPanel == null) return;
        int round = Math.max(1, Math.round(sh * .052f));
        int actionW = Math.round(sh * .222f), actionH = Math.round(sh * .049f);
        int gap = Math.max(2, Math.round(sh * .016f));
        int handle = Math.round(sh * .043f);
        int indexW = Math.round(sh * .050f), indexH = Math.round(sh * .030f);
        baseHeight = Math.min(sh * baseHeightFraction,
                Math.min((sh-actionH-3f*gap)/1.30f, (sw-(hud ? 2f*gap : 2f*(round+gap)))/aspect/1.30f));
        baseHeight = Math.max(1f, baseHeight); baseWidth = baseHeight * aspect;
        int bw = Math.max(1, Math.round(baseWidth)), bh = Math.max(1, Math.round(baseHeight));
        float m = scale / 100f;
        int fw = Math.max(1, Math.round(bw*m)), fh = Math.max(1, Math.round(bh*m));
        int x = hud ? 0 : (sw-fw)/2;
        int y = hud ? 0 : sh-fh;
        place(frame, x, y, fw, fh);
        FrameLayout.LayoutParams panelLp = (FrameLayout.LayoutParams) previewPanel.getLayoutParams();
        if (panelLp.width != bw || panelLp.height != bh) {
            panelLp.width = bw; panelLp.height = bh; previewPanel.setLayoutParams(panelLp);
        }
        previewPanel.setScaleX(m); previewPanel.setScaleY(m);
        place(counter, gap/2, gap/2, resizing ? Math.max(indexW, Math.round(sh*.085f)) : indexW, indexH);
        place(grip, Math.max(0, fw-handle), hud ? Math.max(0, fh-handle) : 0, handle, handle);
        int center = x + fw/2;
        if (hud) {
            int rowY = y+fh+gap;
            place(apply, center-actionW/2, rowY+(round-actionH)/2, actionW, actionH);
            place(previous, center-actionW/2-gap-round, rowY, round, round);
            place(next, center+actionW/2+gap, rowY, round, round);
            // Small variants still keep the left arrow inside the viewport.
            if (center-actionW/2-gap-round < 0) {
                place(previous, 0, rowY, round, round);
                place(apply, round+gap, rowY+(round-actionH)/2, actionW, actionH);
                place(next, round+2*gap+actionW, rowY, round, round);
            }
        } else {
            place(apply, center-actionW/2, y-gap-actionH, actionW, actionH);
            place(previous, x-gap-round, y+(fh-round)/2, round, round);
            place(next, x+fw+gap, y+(fh-round)/2, round, round);
        }
        place(close, sw-gap-round, gap, round, round);
    }
    private static void place(View view, int x, int y, int width, int height) {
        FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) view.getLayoutParams();
        if (lp.width == width && lp.height == height && lp.leftMargin == x && lp.topMargin == y) return;
        lp.gravity = Gravity.TOP | Gravity.LEFT; lp.leftMargin = x; lp.topMargin = y;
        lp.width = width; lp.height = height; view.setLayoutParams(lp);
    }
    private static void text(View root, int id, String value) { ((TextView) root.findViewById(id)).setText(value); }
    private static void stat(View root, int bar, int label, int value) { ((ProgressBar) root.findViewById(bar)).setProgress(value); text(root, label, String.valueOf(value)); }
    private static void image(View root, int id, int drawable) { ImageView v = root.findViewById(id); v.setImageResource(drawable); v.setVisibility(View.VISIBLE); }
    private static void radar(View root, int id) {
        ImageView v = root.findViewById(id);
        GradientDrawable placeholder = new GradientDrawable();
        placeholder.setShape(GradientDrawable.OVAL); placeholder.setColor(0xB0225661);
        v.setImageDrawable(placeholder); v.setVisibility(View.VISIBLE);
    }
    private static void disableInput(View v) {
        v.setClickable(false); v.setLongClickable(false); v.setFocusable(false);
        if (v instanceof ViewGroup) { ViewGroup g = (ViewGroup) v; for (int i=0; i<g.getChildCount(); i++) disableInput(g.getChildAt(i)); }
    }
}
