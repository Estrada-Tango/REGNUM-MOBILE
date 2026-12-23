package com.multirium.mobile.gui.speedometr;

import android.app.Activity;
import android.view.LayoutInflater;
import android.view.View;
import android.view.animation.AnimationUtils;
import android.widget.TextView;
import android.graphics.Typeface;
import java.util.Locale;

import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import com.multirium.mobile.databinding.SpeedometerFragmentBinding;
import com.multirium.mobile.databinding.SpeedometerOldBinding;
import com.multirium.mobile.gui.util.InterfaceStyle;

public class Speedometr {
    private final int BUTTON_TURN_LEFT = 2;
    private final int BUTTON_TURN_RIGHT = 3;
    private final int BUTTON_TURN_ALL = 4;
    private final int BUTTON_ENGINE = 0;
    private final int BUTTON_LIGHT = 1;
    private final int BUTTON_DOOR = 5;
    private final int BUTTON_FAR = 6;

    private final SpeedometerFragmentBinding binding;
    private final SpeedometerOldBinding old;
    private boolean indicators = false;
    private long lastMileage = Long.MIN_VALUE;
    private Activity activity;
    private long lastStartClick = 0;

    native void nativeSendClick(int id);
    native void nativeInit();

    private final int turnlight_tick_sound_1 = Samp.soundPool.load(Samp.activity, R.raw.turnlight_tick_1, 0);
    private final int turnlight_tick_sound_2 = Samp.soundPool.load(Samp.activity, R.raw.turnlight_tick_2, 0);

    public Speedometr(Activity activity) {
        this.activity = activity;
        binding = SpeedometerFragmentBinding.inflate(LayoutInflater.from(activity));
        old = SpeedometerOldBinding.inflate(LayoutInflater.from(activity), binding.getRoot(), false);
        binding.getRoot().addView(old.getRoot(), 0, new androidx.constraintlayout.widget.ConstraintLayout.LayoutParams(-1, -1));
        old.getRoot().setVisibility(View.INVISIBLE);
        attachOldButton(old.oldLights, BUTTON_LIGHT);
        old.oldLights.setOnLongClickListener(v -> { nativeSendClick(BUTTON_FAR); return true; });
        attachOldButton(old.oldEngine, BUTTON_ENGINE);
        attachOldButton(old.oldHazards, BUTTON_TURN_ALL);
        attachOldButton(old.oldLeftSignal, BUTTON_TURN_LEFT);
        attachOldButton(old.oldRightSignal, BUTTON_TURN_RIGHT);
        attachOldButton(old.oldLock, BUTTON_DOOR);
        old.oldSpeedValue.setOnClickListener(v -> Samp.getInstance().requestVehicleRadial());
        View.OnLayoutChangeListener panelLayout = (v, l, t, r, b, ol, ot, or, ob) -> scalePanels();
        binding.lrVehiclePanel.addOnLayoutChangeListener(panelLayout);
        old.oldSpeedometerPanel.addOnLayoutChangeListener(panelLayout);

        binding.engineStart.setOnClickListener(v -> {
            long now = android.os.SystemClock.elapsedRealtime();
            if (now - lastStartClick < 600) return;
            lastStartClick = now;
            nativeSendClick(7);
            v.startAnimation(AnimationUtils.loadAnimation(activity, R.anim.button_click));
        });
        binding.healthProgress.setMax(100);
        binding.fuelProgress.setMax(100);

        binding.lights.setOnClickListener(v -> {
            nativeSendClick(BUTTON_LIGHT);
            v.startAnimation(AnimationUtils.loadAnimation(activity, R.anim.button_click));
        });
        // Keep high-beam action accessible without adding an extra icon to the LR layout.
        binding.lights.setOnLongClickListener(v -> {
            nativeSendClick(BUTTON_FAR);
            v.startAnimation(AnimationUtils.loadAnimation(activity, R.anim.button_click));
            return true;
        });
        binding.engineIcon.setOnClickListener(v -> {
            nativeSendClick(BUTTON_ENGINE);
            v.startAnimation(AnimationUtils.loadAnimation(activity, R.anim.button_click));
        });
        binding.doorIcon.setOnClickListener(v -> {
            nativeSendClick(BUTTON_DOOR);
            v.startAnimation(AnimationUtils.loadAnimation(activity, R.anim.button_click));
        });
        // Use Manrope if it is already installed in the client's own res/font.
        int font = activity.getResources().getIdentifier("manrope_medium", "font", activity.getPackageName());
        if (font != 0 && android.os.Build.VERSION.SDK_INT >= 26) {
            Typeface typeface = activity.getResources().getFont(font);
            for (TextView text : new TextView[]{binding.speed, binding.fuelText, binding.healthText, binding.odometerValue}) {
                text.setTypeface(typeface);
            }
        }

        binding.emergency.setOnClickListener(v -> {
            nativeSendClick(BUTTON_TURN_ALL);
            v.startAnimation(AnimationUtils.loadAnimation(activity, R.anim.button_click));
        });

        binding.leftTurnLight.setOnClickListener(v -> {
            nativeSendClick(BUTTON_TURN_LEFT);
            v.startAnimation(AnimationUtils.loadAnimation(activity, R.anim.button_click));
        });

        binding.rightTurnLight.setOnClickListener(v -> {
            nativeSendClick(BUTTON_TURN_RIGHT);
            v.startAnimation(AnimationUtils.loadAnimation(activity, R.anim.button_click));
        });

        binding.speed.setOnClickListener(v -> {
            Samp.getInstance().requestVehicleRadial();
        });
        applyInterfaceStyle();
        nativeInit();
    }

    private void attachOldButton(View button, int id) {
        button.setOnClickListener(v -> {
            nativeSendClick(id);
            v.startAnimation(AnimationUtils.loadAnimation(activity, R.anim.button_click));
        });
    }

    private void scalePanels() {
        int scale = InterfaceStyle.scale(activity, false);
        InterfaceStyle.scalePanel(binding.lrVehiclePanel, scale, false);
        InterfaceStyle.scalePanel(old.oldSpeedometerPanel, scale, false);
    }

    public void applyInterfaceStyle() {
        boolean classic = InterfaceStyle.version(activity, false) == InterfaceStyle.OLD;
        binding.lrVehiclePanel.setVisibility(classic ? View.INVISIBLE : View.VISIBLE);
        binding.doorIcon.setVisibility(classic ? View.INVISIBLE : View.VISIBLE);
        old.getRoot().setVisibility(classic ? View.VISIBLE : View.INVISIBLE);
        scalePanels();
    }

    public void showMenu(boolean toggle) {
        indicators = !toggle;
    }

    public void show() {
        activity.runOnUiThread(() -> {
            if (this.binding.getRoot() != null) {
                Samp.getInstance().getBackUILayout().removeView(binding.getRoot());
            }
            binding.engineStart.setVisibility(View.GONE);
            Samp.getInstance().getBackUILayout().addView(binding.getRoot(), -1, -1);
            binding.getRoot().setVisibility(View.VISIBLE);
        });
    }

    public void tempToggle(boolean toggle) {
        activity.runOnUiThread(() -> {
            binding.getRoot().setVisibility(toggle ? View.VISIBLE : View.GONE);
        });
    }

    public void hide() {
        activity.runOnUiThread(() -> {
            Samp.getInstance().closeVehicleRadial();
            if (this.binding.getRoot() != null) {
                Samp.getInstance().getBackUILayout().removeView(binding.getRoot());
            }
        });
    }

    public enum TurnLightState {
        TURNLIGHT_OFF,
        TURNLIGHT_LEFT,
        TURNLIGHT_RIGHT,
        TURNLIGHT_ALL
    }

    private boolean lastTurnPhase;
    private int lastTurnState = -1;

    public void updateTurn(boolean isTurn, int state) {
        activity.runOnUiThread(() -> {
            boolean active = isTurn && state != TurnLightState.TURNLIGHT_OFF.ordinal();
            boolean left = active && (state == TurnLightState.TURNLIGHT_LEFT.ordinal()
                    || state == TurnLightState.TURNLIGHT_ALL.ordinal());
            boolean right = active && (state == TurnLightState.TURNLIGHT_RIGHT.ordinal()
                    || state == TurnLightState.TURNLIGHT_ALL.ordinal());
            boolean all = active && state == TurnLightState.TURNLIGHT_ALL.ordinal();
            old.oldLeftSignal.setSelected(left);
            old.oldRightSignal.setSelected(right);
            old.oldHazards.setSelected(all);
            binding.leftTurnLight.setImageResource(left ? R.drawable.lr_game_speedometer_new_new_speedometer_turn_left_on : R.drawable.lr_game_speedometer_new_new_speedometer_turn_left);
            binding.rightTurnLight.setImageResource(right ? R.drawable.lr_game_speedometer_new_new_speedometer_turn_right_on : R.drawable.lr_game_speedometer_new_new_speedometer_turn_right);
            binding.emergency.setImageResource(all ? R.drawable.lr_game_speedometer_new_new_speedometer_alarm_on : R.drawable.lr_game_speedometer_new_new_speedometer_alarm);
            if (lastTurnState != -1 && (lastTurnPhase != active || (active && lastTurnState != state))) {
                Samp.soundPool.play(active ? turnlight_tick_sound_2 : turnlight_tick_sound_1, 0.1f, 0.2f, 1, 0, 1.0f);
            }
            lastTurnPhase = active;
            lastTurnState = state;
        });
    }

    public void updateSpeed(int speed) {
        activity.runOnUiThread(() -> {
            binding.speed.setText(Integer.toString(speed));
            old.oldSpeedValue.setText(Integer.toString(speed));
            old.oldSpeedArc.setSpeed(speed);
            binding.lrSpeedArc.setSpeed(speed);
        });
    }

    public void update(int fuel, int hp, int engine, int light, int lock, boolean startRequired) {
        activity.runOnUiThread(() -> {
            int visibility = startRequired ? View.VISIBLE : View.GONE;
            if (binding.engineStart.getVisibility() != visibility) binding.engineStart.setVisibility(visibility);
            int healthPercent = Math.min(100, Math.max(0, hp / 10));
            binding.healthProgress.setProgress(healthPercent);
            old.oldHealthValue.setText(healthPercent + "%");
            old.oldFuelValue.setText(String.format(Locale.ROOT, "%03d", Math.max(0, fuel)));
            old.oldEngine.setSelected(engine != 0);
            old.oldLights.setSelected(light != 0);
            old.oldLock.setAlpha(lock != 0 ? 1f : 0.45f);
            binding.fuelProgress.setProgress(Math.min(100, Math.max(0, fuel)));
            binding.healthText.setText(healthPercent + "%");
            // Display the supplied fuel value, without inventing a unit or clamping it to 100.
            binding.fuelText.setText(String.format(Locale.ROOT, "%03d", Math.max(0, fuel)));
            binding.fuelIcon.setImageResource(fuel <= 5 ? R.drawable.lr_game_speedometer_new_new_speedometer_fuel_danger : R.drawable.lr_game_speedometer_new_new_speedometer_fuel);
            binding.healthIcon.setImageResource(healthPercent <= 20 ? R.drawable.lr_game_speedometer_new_new_speedometer_health_danger : R.drawable.lr_game_speedometer_new_new_speedometer_health);
            // Native flag convention assumed: zero = off/unlocked, nonzero = on/locked.
            binding.engineIcon.setImageResource(engine != 0 ? R.drawable.lr_game_speedometer_new_new_speedometer_engine_on : R.drawable.lr_game_speedometer_new_new_speedometer_engine);
            binding.lights.setImageResource(light != 0 ? R.drawable.lr_game_speedometer_new_new_speedometer_light_on : R.drawable.lr_game_speedometer_new_new_speedometer_light);
            binding.doorIcon.setImageResource(lock != 0 ? R.drawable.lr_speedometer_lock_closed : R.drawable.lr_preview_lock);
        });
    }

    // Optional: call from the real vehicle mileage source when it becomes available.
    // No fake odometer value and no new JNI entry point.
    public void updateMileage(long mileage) {
        activity.runOnUiThread(() -> {
            if (lastMileage == mileage) return;
            lastMileage = mileage;
            boolean available = mileage >= 0;
            binding.odometerBg.setVisibility(available ? View.VISIBLE : View.INVISIBLE);
            binding.odometerValue.setVisibility(available ? View.VISIBLE : View.INVISIBLE);
            binding.odometerValue.setText(available ? String.format(Locale.ROOT, "%06d", mileage) : "");
            old.oldOdometerValue.setText(available ? String.format(Locale.ROOT, "%06d", mileage) : "—");
        });
    }
}
