package com.multirium.mobile.gui.hud;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.graphics.Color;
import android.os.Handler;
import android.os.Looper;
import android.text.Html;
import android.util.Log;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ImageView;

import com.joom.paranoid.Obfuscate;
import com.multirium.mobile.R;
import com.multirium.mobile.common.EasyAnimation;
import com.multirium.mobile.core.Samp;
import com.multirium.mobile.databinding.HudBinding;
import com.multirium.mobile.databinding.HudOldBinding;
import com.multirium.mobile.gui.util.InterfaceStyle;
import android.view.MotionEvent;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.IOException;
import java.text.DecimalFormat;
import java.text.DecimalFormatSymbols;
import java.text.SimpleDateFormat;
import java.util.Calendar;
import java.util.Locale;
import java.util.Timer;
import java.util.TimerTask;

@Obfuscate
public class HudManager {
    private final Activity activity;
    private final HudBinding binding;
    private final HudOldBinding old;
    private final HudMapOverlay mapOverlay;
    private boolean oldSelected;
    private boolean voiceHeld;
    private int lastOldWeapon = -1;
    private final DecimalFormat formatter;
    private boolean isShow;
    private boolean isHudSetPos;
    private int current_real_money;
    private int current_visual_money;
    private Thread thread_update_money;
    private final Handler hudClock = new Handler(Looper.getMainLooper());
    private String hudVersion = "";
    private boolean externalPerformance = false;
    private int lastHealth = -1;
    private int lastArmour = -1;
    private String playerName = "EUROPA MOBILE";
    private int playerId = 0;
    private boolean isTimeUpdaterRunning = false;

    public ViewGroup viewGroup;
    public ImageView hud_passenger_btn;

    private static final int BUTTON_MENU = 0;
    private static final int BUTTON_QUEST = 1;
    private static final int BUTTON_DROP = 2;
    private static final int BUTTON_PASSENGER = 3;

    native void HudInit();
    native void alt();
    native void N();
    native void onWeaponChanged();
    native void SetRadarBgPos(float x1, float y1, float x2, float y2);
    native void nativeSendClick(int id);
    native void nativeClick(int id);
    native void nativePassenger();
    native void nativeCycleCamera();
    native void nativeBoolShowHud(boolean toggle);
    native void nativeVoiceStart();
    native void nativeVoiceStop();

    @SuppressLint("ClickableViewAccessibility")
    public HudManager(Activity activity) {
        this.activity = activity;

        binding = HudBinding.inflate(LayoutInflater.from(activity));
        viewGroup = binding.getRoot();
        old = HudOldBinding.inflate(LayoutInflater.from(activity), binding.hudMain, false);
        // Only the player panel changes. Task, server info, debug and quick actions stay shared.
        binding.hudMain.addView(old.getRoot(), 1, new androidx.constraintlayout.widget.ConstraintLayout.LayoutParams(-1, -1));
        old.getRoot().setVisibility(View.INVISIBLE);
        old.oldPhoneButton.setEnabled(true);
        old.oldPhoneButton.setAlpha(1f);
        old.oldPhoneButton.setOnClickListener(v -> Samp.getInstance().requestPhone());
        binding.phoneButton.setOnClickListener(v -> Samp.getInstance().requestPhone());
        binding.tabletBtn.setOnClickListener(v -> Samp.getInstance().requestPhone());
        old.oldMenuBg.setOnClickListener(v -> Samp.getInstance().toggleQuickMenu());
        old.oldMenuLabel.setOnClickListener(v -> Samp.getInstance().toggleQuickMenu());
        old.oldWeaponIcon.setOnClickListener(v -> onWeaponChanged());
        old.oldVoiceButton.setOnTouchListener((v, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    if (!voiceHeld) { voiceHeld = true; nativeVoiceStart(); v.setSelected(true); }
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    releaseVoice(); return true;
                default: return true;
            }
        });
        mapOverlay = new HudMapOverlay(activity);
        androidx.constraintlayout.widget.ConstraintLayout.LayoutParams mp = new androidx.constraintlayout.widget.ConstraintLayout.LayoutParams(-1, -1);
        binding.hudMain.addView(mapOverlay, mp);
        View.OnLayoutChangeListener radarLayout = (v, l, t, r, b, ol, ot, or, ob) -> {
            updatePanelScale();
            applyRadarPosition();
        };
        binding.lrPlayerPanel.addOnLayoutChangeListener(radarLayout);
        old.oldHudPanel.addOnLayoutChangeListener(radarLayout);
        viewGroup.addOnLayoutChangeListener(radarLayout);
        viewGroup.getViewTreeObserver().addOnWindowFocusChangeListener(focused -> {
            if (!focused) releaseVoice();
        });
        Samp.getInstance().getBackUILayout().addView(viewGroup, -1, -1);
        HudInit();
        hud_passenger_btn = addVehicleAction(R.drawable.axiom_passenger_door,"Сесть пассажиром",.875f,.48f,.145f);
        hud_passenger_btn.setVisibility(View.GONE);
        hud_passenger_btn.setOnClickListener(v -> nativePassenger());
        ImageView cameraMode = addVehicleAction(R.drawable.lr_game_hud_overlays_camera_butt,"Сменить вид камеры",.858f,.025f,.075f);
        cameraMode.setOnClickListener(v -> nativeCycleCamera());

        loadPlayerNameFromSettings();
        refreshSelectedServer();
        updatePlayerInfoDisplay();

        formatter = new DecimalFormat();
        DecimalFormatSymbols symbols = DecimalFormatSymbols.getInstance();
        symbols.setGroupingSeparator('.');
        formatter.setDecimalFormatSymbols(symbols);

        renderWanted(0);
        binding.hudWantedTxt.setVisibility(View.GONE);

        EasyAnimation.INSTANCE.setOnClickListenerWithAnim(binding.menuBtn, () -> {
            Samp.getInstance().toggleQuickMenu();
            return null;
        });

        EasyAnimation.INSTANCE.setOnClickListenerWithAnim(binding.shopBtn, () -> {
            Samp.getInstance().requestDonate();
            return null;
        });

        binding.inventoryBtn.setOnClickListener(v -> Samp.getInstance().requestInventory());
        binding.collapse.setOnClickListener(v -> {
            boolean expanded = binding.calendar.getVisibility() == View.VISIBLE;
            binding.calendar.setVisibility(expanded ? View.INVISIBLE : View.VISIBLE);
            if (Samp.getInstance().recorderUi != null) Samp.getInstance().recorderUi.refresh();
            binding.collapse.setRotation(expanded ? 180f : 0f);
        });
        if (Samp.getInstance().recorderUi != null) Samp.getInstance().recorderUi.attach(binding.recorder, binding.calendar, binding.hudMain);
        hudVersion = HudPerformance.buildType(activity) + " " + HudPerformance.architecture()
                + " (v" + HudPerformance.buildVersion(activity) + ")";
        refreshPerformance();

        isShow = false;
        applyInterfaceStyle();
        viewVisible(viewGroup, View.GONE);
    }

    private void loadPlayerNameFromSettings() {
        try {
            File file = new File(activity.getExternalFilesDir(null), "Samp/settings.ini");
            if (!file.exists()) return;

            BufferedReader reader = new BufferedReader(new FileReader(file));
            String line;
            String rawName = null;

            while ((line = reader.readLine()) != null) {
                if (line.trim().startsWith("name")) {
                    String[] parts = line.split("=");
                    if (parts.length >= 2) {
                        rawName = parts[1].trim();
                        break;
                    }
                }
            }
            reader.close();

            if (rawName == null || rawName.equals("EUROPA MOBILE")) {
                reader = new BufferedReader(new FileReader(file));
                boolean inClientSection = false;
                while ((line = reader.readLine()) != null) {
                    line = line.trim();
                    if (line.startsWith("[") && line.endsWith("]")) {
                        inClientSection = line.equalsIgnoreCase("[client]");
                        continue;
                    }
                    if (inClientSection && line.startsWith("name")) {
                        String[] parts = line.split("=");
                        if (parts.length >= 2) {
                            rawName = parts[1].trim();
                            break;
                        }
                    }
                }
                reader.close();
            }

            if (rawName != null && !rawName.isEmpty()) {
                playerName = formatPlayerName(rawName);
                Log.d("HudManager", "Formatted player name: " + playerName);
            }
        } catch (IOException e) {
            Log.e("HudManager", "Error reading Samp settings: " + e.getMessage());
        }
    }

    private String formatPlayerName(String rawName) {
        if (rawName == null || rawName.isEmpty()) {
            return "EUROPA MOBILE";
        }
        String formatted = rawName.replace('_', ' ');
        return formatted.toUpperCase(Locale.getDefault());
    }

    private String getCurrentDateTime() {
        SimpleDateFormat sdf = new SimpleDateFormat("dd.MM.yyyy, HH:mm:ss", Locale.getDefault());
        return sdf.format(Calendar.getInstance().getTime());
    }

    private void updatePlayerInfoDisplay() {
        if (binding.idAndNick != null) {
            binding.idAndNick.setText("ID " + playerId + " : " + playerName);
        }
        if (binding.dateTime != null) {
            binding.dateTime.setText(getCurrentDateTime());
            binding.lrServerInfo.setTime(getCurrentDateTime());
        }
    }

    private final Runnable hudTick = new Runnable() {
        @Override public void run() {
            if (!isTimeUpdaterRunning || activity.isFinishing() || activity.isDestroyed()) {
                isTimeUpdaterRunning = false;
                return;
            }
            updatePlayerInfoDisplay();
            refreshPerformance();
            hudClock.postDelayed(this, 1000);
        }
    };

    private void startTimeUpdater() {
        if (isTimeUpdaterRunning) return;
        isTimeUpdaterRunning = true;
        hudClock.post(hudTick);
    }

    private void stopTimeUpdater() {
        isTimeUpdaterRunning = false;
        hudClock.removeCallbacks(hudTick);
    }

    private boolean showRenderDebug() {
        return activity.getSharedPreferences("lr_settings_ui", Activity.MODE_PRIVATE)
                .getBoolean("render_debug", true);
    }

    private void refreshPerformance() {
        if (!showRenderDebug()) { binding.lrFpsLabel.setVisibility(View.INVISIBLE); return; }
        if (externalPerformance) { binding.lrFpsLabel.setVisibility(binding.lrFpsLabel.getText().length() == 0 ? View.INVISIBLE : View.VISIBLE); return; }
        float[] perf = HudPerformance.read();
        float[] d = HudPerformance.debugSnapshot();
        String text = hudVersion + " | FPS " + HudPerformance.fps(perf[0])
                + " | LOSS " + HudPerformance.number(d[0])
                + "\nMEM " + (android.os.Debug.getNativeHeapAllocatedSize() / 1048576L)
                + " | STR " + HudPerformance.number(d[1]) + "/" + HudPerformance.number(d[2])
                + " | TEX " + HudPerformance.number(d[3]) + " Mtex"
                + "\nPOS " + HudPerformance.coordinate(d[4]) + " " + HudPerformance.coordinate(d[5]) + " " + HudPerformance.coordinate(d[6]);
        binding.lrFpsLabel.setText(text);
        binding.lrFpsLabel.setVisibility(View.VISIBLE);
    }

    public void updatePlayerInfo(String str, int i) {
        this.playerName = formatPlayerName(str);
        this.playerId = i;
        activity.runOnUiThread(this::updatePlayerInfoDisplay);
    }

    private void animateButtonPress(ImageView button) {
        button.animate()
                .scaleX(0.8f)
                .scaleY(0.8f)
                .setDuration(100)
                .withEndAction(() -> {
                    button.animate()
                            .scaleX(1.0f)
                            .scaleY(1.0f)
                            .setDuration(100)
                            .start();
                })
                .start();

        button.animate()
                .alpha(0.5f)
                .setDuration(100)
                .withEndAction(() -> {
                    button.animate()
                            .alpha(1.0f)
                            .setDuration(100)
                            .start();
                })
                .start();
    }

    private void setupButtonWithAnimation(ImageView button, int buttonId) {
        button.setOnClickListener(v -> {
            animateButtonPress(button);
            nativeClick(buttonId);
        });
    }

    private ImageView addVehicleAction(int res,String desc,float x,float y,float fraction) {
        ImageView v=new ImageView(activity);v.setImageResource(res);v.setContentDescription(desc);v.setScaleType(ImageView.ScaleType.FIT_CENTER);v.setFocusable(true);
        android.widget.FrameLayout host=new android.widget.FrameLayout(activity);host.setClipChildren(false);
        androidx.constraintlayout.widget.ConstraintLayout.LayoutParams fill=new androidx.constraintlayout.widget.ConstraintLayout.LayoutParams(-1,-1);
        binding.hudMain.addView(host,fill);host.addView(v,new android.widget.FrameLayout.LayoutParams(1,1));
        View.OnLayoutChangeListener align=(w,l,t,r,b,ol,ot,orr,ob)->{int h=host.getHeight(),width=host.getWidth();if(h<=0||width<=0)return;int size=Math.max(24,Math.round(h*fraction));android.widget.FrameLayout.LayoutParams p=(android.widget.FrameLayout.LayoutParams)v.getLayoutParams();if(p.width!=size||p.height!=size){p.width=size;p.height=size;v.setLayoutParams(p);}v.setTranslationX(Math.max(0,Math.min(width-size,width*x-size/2f)));v.setTranslationY(Math.max(0,Math.min(h-size,h*y+(y<.1f?0:-size/2f))));};
        host.addOnLayoutChangeListener(align);return v;
    }
    public void setPassengerAvailable(boolean visible){activity.runOnUiThread(()->{if(hud_passenger_btn!=null)hud_passenger_btn.setVisibility(visible?View.VISIBLE:View.GONE);});}
    public void ShowVehButtonG() {
        if (hud_passenger_btn != null) {
            activity.runOnUiThread(() -> {
                hud_passenger_btn.setVisibility(View.VISIBLE);
                hud_passenger_btn.startAnimation(
                        android.view.animation.AnimationUtils.loadAnimation(activity, R.anim.button_show_alpha));
                Log.d("HudManager", "ShowVehButtonG: Passenger button shown");
            });
        }
    }

    public void HideVehButtonG() {
        if (hud_passenger_btn != null) {
            activity.runOnUiThread(() -> hud_passenger_btn.setVisibility(View.GONE));
            Log.d("HudManager", "HideVehButtonG: Passenger button hidden");
        }
    }

    private boolean modalHudHidden;
    public void setModalHudHidden(boolean hide) {
        modalHudHidden=hide;
        viewGroup.setAlpha(hide?0f:1f);
        nativeBoolShowHud(isShow&&!hide);
    }
    public void toggleAll(boolean toggle, boolean isChat) {
        isShow = toggle;
        nativeBoolShowHud(isShow&&!modalHudHidden);
        activity.runOnUiThread(() -> {
            Log.d("HudManager", "toggleAll: " + toggle);
            if(!toggle) Samp.getInstance().closeQuickMenu();
            if (toggle) {
                viewVisible(viewGroup, View.VISIBLE);
                setupRadarPosition();
                startTimeUpdater();
            } else {
                viewVisible(viewGroup, View.GONE);
                releaseVoice();
                stopTimeUpdater();
            }
        });
    }

    public void releaseVoice() {
        if (voiceHeld) { voiceHeld = false; nativeVoiceStop(); old.oldVoiceButton.setSelected(false); }
    }

    public void applyInterfaceStyle() {
        oldSelected = InterfaceStyle.version(activity, true) == InterfaceStyle.OLD;
        if (!oldSelected) releaseVoice();
        binding.lrPlayerPanel.setVisibility(oldSelected ? View.INVISIBLE : View.VISIBLE);
        old.getRoot().setVisibility(oldSelected ? View.VISIBLE : View.INVISIBLE);
        binding.phoneButton.setVisibility(oldSelected ? View.GONE : View.VISIBLE);
        updatePanelScale();
        setupRadarPosition();
    }

    private void updatePanelScale() {
        int percent = InterfaceStyle.scale(activity, true);
        InterfaceStyle.scalePanel(binding.lrPlayerPanel, percent, true);
        InterfaceStyle.scalePanel(old.oldHudPanel, percent, true);
    }

    private void setupRadarPosition() {
        binding.imageView20.setAlpha(0f);
        binding.imageView20.setVisibility(View.INVISIBLE);
        // A single persistent layout listener handles both variants, not one listener per switch.
        viewGroup.post(this::applyRadarPosition);
    }

    private void applyRadarPosition() {
        if (!isShow || viewGroup.getVisibility() != View.VISIBLE) return;
        View anchor = oldSelected ? old.radarPreview : binding.imageView22;
        int[] location = new int[2], root = new int[2];
        anchor.getLocationOnScreen(location);
        viewGroup.getLocationOnScreen(root);
        float scale = InterfaceStyle.scale(activity, true) / 100f;
        float width = anchor.getWidth() * scale, height = anchor.getHeight() * scale;
        int screenWidth = viewGroup.getWidth(), screenHeight = viewGroup.getHeight();
        if (width <= 0 || height <= 0 || screenWidth <= 0 || screenHeight <= 0) return;
        float inset = Math.max(2f * activity.getResources().getDisplayMetrics().density * scale,
                Math.min(width, height) * 0.015f);
        float diameter = Math.min(width, height) - 2f * inset;
        if (diameter <= 0) return;
        float cx = location[0] - root[0] + width / 2f;
        float cy = location[1] - root[1] + height / 2f;
        SetRadarBgPos((cx - diameter / 2f) / screenWidth,
                (cy - diameter / 2f) / screenHeight,
                (cx + diameter / 2f) / screenWidth,
                (cy + diameter / 2f) / screenHeight);
        mapOverlay.setBounds(cx-diameter/2f,cy-diameter/2f,cx+diameter/2f,cy+diameter/2f);
        isHudSetPos = true;
    }

    public void UpdateHudInfo(int health, int armour) {
        activity.runOnUiThread(() -> {
            if (lastHealth != health) {
                float healthProgress = Math.max(0.0f, Math.min(1.0f, health / 100.0f));
                if (binding.hpProgress != null) {
                    binding.hpProgress.setProgress(healthProgress);
                }
                binding.lrHealthValue.setText(String.valueOf(Math.max(0, health)));
                old.oldStatProgress0.setProgress(Math.max(0, Math.min(100, health)));
                old.oldStatValue0.setText(String.valueOf(Math.max(0, health)));
                lastHealth = health;
            }

            if (lastArmour != armour) {
                float armorProgress = Math.max(0.0f, Math.min(1.0f, armour / 100.0f));
                if (binding.armorProgress != null) {
                    binding.armorProgress.setProgress(armorProgress);
                }
                binding.lrArmorValue.setText(String.valueOf(Math.max(0, armour)));
                old.oldStatProgress1.setProgress(Math.max(0, Math.min(100, armour)));
                old.oldStatValue1.setText(String.valueOf(Math.max(0, armour)));
                lastArmour = armour;
            }
        });
    }

    public void UpdateAmmo(int weaponid, int ammo, int ammoclip) {
        activity.runOnUiThread(() -> {
            if (lastOldWeapon != weaponid) {
                int resId = activity.getResources().getIdentifier("lr_game_shared_weapon_" + weaponid, "drawable", activity.getPackageName());
                if (resId == 0) resId = activity.getResources().getIdentifier("weapon_" + weaponid, "drawable", activity.getPackageName());
                old.oldWeaponIcon.setImageResource(resId != 0 ? resId : R.drawable.weapon_0);
                lastOldWeapon = weaponid;
            }
            boolean showAmmo = weaponid > 15 && weaponid < 44 && weaponid != 21;
            old.oldAmmo.setVisibility(showAmmo ? View.VISIBLE : View.GONE);
            if (showAmmo) old.oldAmmo.setText(ammo >= ammoclip ? ammoclip + " / " + (ammo - ammoclip) : String.valueOf(ammo));
            if (weaponid == 0 || weaponid == 1) {
                binding.weaponContainer.setVisibility(View.GONE);
                binding.weapon.setImageResource(R.drawable.weapon_0);
                return;
            }

            binding.weaponContainer.setVisibility(View.VISIBLE);

            int id = activity.getResources().getIdentifier("weapon_" + weaponid, "drawable", activity.getPackageName());
            binding.weapon.setImageResource(id != 0 ? id : R.drawable.weapon_0);

            if (weaponid > 15 && weaponid < 44 && weaponid != 21) {
                if (ammo >= ammoclip) {
                    String ss = String.format("%d<font color='#B0B0B0'> / %d</font>", ammoclip, ammo - ammoclip);
                    binding.weaponCartridges.setText(Html.fromHtml(ss));
                } else {
                    binding.weaponCartridges.setText(String.valueOf(ammo));
                }
            } else {
                binding.weaponCartridges.setText("∞");
                binding.weaponClip.setText("");
            }
        });
    }

    public void setMoneyImmediate(int money) {
        current_real_money = money;
        current_visual_money = money;
        activity.runOnUiThread(() -> {
            if (binding.moneyCount != null) {
                binding.moneyCount.setText(formatter.format(money));
                old.oldMoneyValue.setText(formatter.format(money));
            }
        });
    }

    public void updateMoney(int money) {
        int old_money = current_real_money;

        if (old_money == 0 || Math.abs(money - old_money) > 100000) {
            setMoneyImmediate(money);
            return;
        }

        current_real_money = money;

        if (thread_update_money != null && thread_update_money.isAlive()) {
            thread_update_money.interrupt();
        }

        thread_update_money = new Thread(() -> {
            try {
                if (current_real_money > current_visual_money) {
                    int diff = current_real_money - current_visual_money;
                    int step = Math.max(1, diff / 30);
                    while (current_visual_money < current_real_money) {
                        Thread.sleep(5);
                        current_visual_money = Math.min(current_visual_money + step, current_real_money);
                        updateMoneyDisplay();
                    }
                } else if (current_real_money < current_visual_money) {
                    int diff = current_visual_money - current_real_money;
                    int step = Math.max(1, diff / 30);
                    while (current_visual_money > current_real_money) {
                        Thread.sleep(5);
                        current_visual_money = Math.max(current_visual_money - step, current_real_money);
                        updateMoneyDisplay();
                    }
                }
                current_visual_money = current_real_money;
                updateMoneyDisplay();
            } catch (InterruptedException e) {
                current_visual_money = current_real_money;
                updateMoneyDisplay();
            }
        });
        thread_update_money.start();
    }

    private void updateMoneyDisplay() {
        activity.runOnUiThread(() -> {
            if (binding.moneyCount != null) {
                binding.moneyCount.setText(formatter.format(current_visual_money));
                old.oldMoneyValue.setText(formatter.format(current_visual_money));
            }
        });
    }

    private void renderWanted(int wantedLVL) {
        int level = Math.max(0, Math.min(6, wantedLVL));
        ImageView[] stars = {binding.hudWanted, binding.lrWanted2, binding.lrWanted3,
                binding.lrWanted4, binding.lrWanted5, binding.lrWanted6};
        for (int i = 0; i < stars.length; i++) {
            stars[i].setVisibility(View.VISIBLE);
            stars[i].setImageResource(i < level ? R.drawable.lr_game_hud_hud_star_fill
                    : R.drawable.lr_game_hud_hud_star_empty);
        }
        binding.hudWantedTxt.setVisibility(View.GONE);
        ImageView[] oldStars = {old.oldWanted1, old.oldWanted2, old.oldWanted3,
                old.oldWanted4, old.oldWanted5, old.oldWanted6};
        for (int i = 0; i < oldStars.length; i++) {
            oldStars[i].setVisibility(i < level ? View.VISIBLE : View.GONE);
            oldStars[i].setImageResource(R.drawable.lr_old_star_fill);
        }
    }

    public void UpdateWanted(int wantedLVL) {
        activity.runOnUiThread(() -> renderWanted(wantedLVL));
    }

    // Call only from a real existing hunger source; no JNI or network protocol is invented.
    public void updateHunger(int hunger) {
        activity.runOnUiThread(() -> {
            int value = Math.max(0, Math.min(100, hunger));
            binding.lrHungerValue.setText(String.valueOf(value));
            old.oldStatProgress2.setProgress(value);
            old.oldStatValue2.setText(String.valueOf(value));
        });
    }

    // Authoritative character progress, independent of job skill XP.
    public void updateLevel(int level, int exp, int maxExp) {
        if (level < 1 || maxExp < 1 || exp < 0 || exp >= maxExp) return;
        activity.runOnUiThread(() -> old.oldLevelValue.setText("LVL " + level + " [EXP " + exp + "/" + maxExp + "]"));
    }

    public void resetLevel() {
        activity.runOnUiThread(() -> old.oldLevelValue.setText("—"));
    }

    public void toggleGps(boolean toggle) {
    }

    public void refreshSelectedServer() {
        activity.runOnUiThread(() -> {
            com.multirium.mobile.launcher.util.SelectedGameServer selected = activity instanceof Samp ? ((Samp)activity).selectedServer : com.multirium.mobile.launcher.util.SelectedGameServer.read(activity);
            if(selected==null) return;
            String name = selected.name;
            String bonus = selected.bonus;
            int color = 0xffffd445;
            String raw = selected.color;
            if (raw != null && !raw.trim().isEmpty()) {
                try { color = Color.parseColor(raw.trim().startsWith("#") ? raw.trim() : "#" + raw.trim()); } catch (IllegalArgumentException ignored) { }
            }
            binding.lrServerInfo.setServer(name, color, bonus);
        });
    }

    public void toggleLogo(boolean toggle) {
        activity.runOnUiThread(() -> {
            if (toggle) refreshSelectedServer();
            if (binding.gameLogo != null) {
                binding.gameLogo.setVisibility(View.GONE);
                binding.lrServerInfo.setVisibility(toggle ? View.VISIBLE : View.INVISIBLE);
            }
        });
    }

    // Optional integration points: use only existing real game events.
    public void setLrQuickActions(View.OnClickListener calendarAction, View.OnClickListener recorderAction) {
        activity.runOnUiThread(() -> {
            binding.calendar.setOnClickListener(calendarAction);
            binding.calendar.setClickable(calendarAction != null);
            binding.recorder.setOnClickListener(recorderAction);
            binding.recorder.setClickable(recorderAction != null);
        });
    }

    private boolean taskDismissed, taskCompleted;
    private void hideCurrentTask() { binding.currentTask.setVisibility(View.GONE); }
    private final Runnable currentTaskAutoHide = this::hideCurrentTask;
    public void updateCurrentTask(int earned, int target) {
        activity.runOnUiThread(() -> {
            if (target <= 0) { hideCurrentTask(); return; }
            binding.taskClose.setOnClickListener(v -> {
                taskDismissed = true;
                hudClock.removeCallbacks(currentTaskAutoHide);
                hideCurrentTask();
            });
            if (taskCompleted) return; // Do not reopen on every subsequent payout.
            final boolean completed = earned >= target;
            if (completed) taskCompleted = true;
            if (taskDismissed && !completed) return;
            binding.taskTitle.setText("Заработать первые\n1000 рублей");
            binding.taskState.setImageResource(completed ? R.drawable.lr_game_hud_overlays_current_task_success : R.drawable.lr_game_hud_overlays_current_task_pending);
            binding.taskTitle.setTextColor(completed ? Color.rgb(65, 205, 70) : Color.WHITE);
            binding.currentTask.setVisibility(View.VISIBLE);
            if (completed) {
                hudClock.removeCallbacks(currentTaskAutoHide);
                hudClock.postDelayed(currentTaskAutoHide, 4500L);
            }
        });
    }
    public void resetCurrentTask() {
        activity.runOnUiThread(() -> {
            taskDismissed = false;
            taskCompleted = false;
            hudClock.removeCallbacks(currentTaskAutoHide);
            hideCurrentTask();
        });
    }
    public void setLrCurrentTask(String title) {
        activity.runOnUiThread(() -> {
            boolean visible = title != null && !title.trim().isEmpty();
            binding.taskTitle.setText(visible ? title : "");
            binding.currentTask.setVisibility(visible ? View.VISIBLE : View.GONE);
        });
    }

    public void setLrServerInfo(String name, int logoResId, String multiplier) {
        activity.runOnUiThread(() -> {
            binding.lrServerInfo.setServer(name == null || name.trim().isEmpty() ? binding.lrServerInfo.getServerName() : name,
                    binding.lrServerInfo.getServerColor(), multiplier);
            if (logoResId != 0) binding.lrServerInfo.setLogo(logoResId);
        });
    }

    public void setLrPerformance(String fpsAndVersion, String frameTiming) {
        activity.runOnUiThread(() -> {
            externalPerformance = fpsAndVersion != null || frameTiming != null;
            if (!externalPerformance) { refreshPerformance(); return; }
            binding.lrFpsLabel.setText((fpsAndVersion == null ? "" : fpsAndVersion) + (frameTiming == null ? "" : "\n" + frameTiming));
            binding.lrFpsLabel.setVisibility(!showRenderDebug() ? View.INVISIBLE : View.VISIBLE);
        });
    }

    public void viewVisible(ViewGroup viewGroup, int visibility) {
        if (viewGroup != null) {
            viewGroup.setAlpha(visibility == View.VISIBLE && !modalHudHidden ? 1.0f : 0.0f);
            viewGroup.setVisibility(visibility);
        }
    }

    public boolean isShow() {
        return isShow;
    }

    public void setShow(boolean show) {
        isShow = show;
    }
}