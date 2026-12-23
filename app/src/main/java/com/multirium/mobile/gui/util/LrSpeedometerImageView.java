package com.multirium.mobile.gui.util;

import android.content.Context;
import android.content.res.Resources;
import android.util.AttributeSet;
import android.widget.ImageView;
import com.multirium.mobile.R;
import java.util.Locale;

/** Maps the legacy speedometer image states without changing existing click listeners. */
public class LrSpeedometerImageView extends ImageView {
    public LrSpeedometerImageView(Context c) { super(c); }
    public LrSpeedometerImageView(Context c, AttributeSet a) { super(c, a); }
    public LrSpeedometerImageView(Context c, AttributeSet a, int s) { super(c, a, s); }

    @Override public void setImageResource(int resId) {
        if (resId == 0) { super.setImageResource(0); return; }
        String name;
        try { name = getResources().getResourceEntryName(resId).toLowerCase(Locale.ROOT); }
        catch (Resources.NotFoundException e) { super.setImageResource(resId); return; }
        boolean off = name.endsWith("_off") || name.endsWith("_passive") || name.endsWith("_inactive");
        boolean on = name.endsWith("_on") || name.endsWith("_active");
        int target = resId;
        if (name.startsWith("speedometer_") && (off || on)) {
            int id = getId();
            if (id == R.id.lights && name.contains("light")) target = on ? R.drawable.lr_game_speedometer_new_new_speedometer_light_on : R.drawable.lr_game_speedometer_new_new_speedometer_light;
            else if (id == R.id.engineIcon && name.contains("engine")) target = on ? R.drawable.lr_game_speedometer_new_new_speedometer_engine_on : R.drawable.lr_game_speedometer_new_new_speedometer_engine;
            else if (id == R.id.emergency && name.contains("emergency")) target = on ? R.drawable.lr_game_speedometer_new_new_speedometer_alarm_on : R.drawable.lr_game_speedometer_new_new_speedometer_alarm;
            else if (id == R.id.leftTurnLight && name.contains("turn")) target = on ? R.drawable.lr_game_speedometer_new_new_speedometer_turn_left_on : R.drawable.lr_game_speedometer_new_new_speedometer_turn_left;
            else if (id == R.id.rightTurnLight && name.contains("turn")) target = on ? R.drawable.lr_game_speedometer_new_new_speedometer_turn_right_on : R.drawable.lr_game_speedometer_new_new_speedometer_turn_right;
        }
        super.setImageResource(target);
    }
}
