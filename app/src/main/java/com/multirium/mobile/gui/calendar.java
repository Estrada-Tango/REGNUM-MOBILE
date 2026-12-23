package com.multirium.mobile.gui;

import android.app.Activity;
import android.os.CountDownTimer;
import android.view.View;
import android.widget.Button;
import android.widget.TextView;
import androidx.constraintlayout.widget.ConstraintLayout;
import com.multirium.mobile.R;
import com.multirium.mobile.gui.util.Utils;
import com.nvidia.devtech.NvEventQueueActivity;
import java.io.UnsupportedEncodingException;
import java.util.Locale;

public class calendar {
    public Activity activity;
    public ConstraintLayout calendar_layout;
    private View closec, hamsterc;
    private TextView timerText;
    private Button buyButton;
    private View[] preezeButtons = new View[7];
    private CountDownTimer countDownTimer;

    private boolean canClaimDaily = false;

    public calendar(Activity activity) {
        this.activity = activity;
        this.calendar_layout = activity.findViewById(R.id.calendar_layout);
        this.closec = activity.findViewById(R.id.closec);
        this.hamsterc = activity.findViewById(R.id.hamsterc);
        this.timerText = activity.findViewById(R.id.textView68);
        this.buyButton = activity.findViewById(R.id.button123);

        // Инициализация кнопок дней 1-7 (прозрачные View поверх иконок в макете)
        for (int i = 0; i < 7; i++) {
            int resId = activity.getResources().getIdentifier("preeze" + (i + 1), "id", activity.getPackageName());
            preezeButtons[i] = activity.findViewById(resId);
        }

        initListeners();

        // По умолчанию скрываем макет при инициализации
        if (this.calendar_layout != null) {
            Utils.HideLayout(this.calendar_layout, false);
        }

        // Таймер (время должен приходить с сервера, тут 24ч для примера)
        startTimer(86400000);
    }

    private void initListeners() {
        if (closec != null) closec.setOnClickListener(v -> close());

        // Главная кнопка (Сезон/Хомяк)
        if (hamsterc != null) {
            hamsterc.setOnClickListener(v -> {
                if (canClaimDaily) {
                    sendCommand("/getcalendarprize");
                }
            });
        }

        // Кнопка "ПРИОБРЕСТИ" (button123 в макете)
        if (buyButton != null) {
            buyButton.setOnClickListener(v -> sendCommand("/buycalendarpass"));
        }

        // Кнопки получения призов по дням
        for (int i = 0; i < preezeButtons.length; i++) {
            final int day = i + 1;
            if (preezeButtons[i] != null) {
                preezeButtons[i].setOnClickListener(v -> sendCommand("/preeze" + day));
            }
        }
    }

    public void startTimer(long millis) {
        if (countDownTimer != null) countDownTimer.cancel();

        countDownTimer = new CountDownTimer(millis, 1000) {
            @Override
            public void onTick(long millisUntilFinished) {
                long hours = (millisUntilFinished / (1000 * 60 * 60)) % 24;
                long mins = (millisUntilFinished / (1000 * 60)) % 60;
                long secs = (millisUntilFinished / 1000) % 60;

                String timeStr = String.format(Locale.getDefault(), "%02d:%02d:%02d", hours, mins, secs);
                if (timerText != null) {
                    timerText.setText("ДОСТУПНО ЧЕРЕЗ: " + timeStr);
                }
                canClaimDaily = false;
            }

            @Override
            public void onFinish() {
                if (timerText != null) {
                    timerText.setText("НАГРАДА ДОСТУПНА!");
                }
                canClaimDaily = true;
            }
        }.start();
    }

    private void sendCommand(String cmd) {
        try {
            NvEventQueueActivity.getInstance().sendCommand(cmd.getBytes("windows-1251"));
        } catch (UnsupportedEncodingException e) {
            e.printStackTrace();
        }
    }

    public void show() {
        if (calendar_layout == null) {
            // Пробуем найти заново, если макет был пересоздан
            this.calendar_layout = activity.findViewById(R.id.calendar_layout);
            if (calendar_layout == null) return;
        }
        Utils.ShowLayout(this.calendar_layout, true);
        NvEventQueueActivity.getInstance().togglePlayer(1);
    }

    public void close() {
        if (calendar_layout == null) return;
        Utils.HideLayout(this.calendar_layout, true);
        NvEventQueueActivity.getInstance().togglePlayer(0);
    }
}