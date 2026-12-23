package com.multirium.mobile.gui.network;

import android.os.CountDownTimer;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.style.ForegroundColorSpan;
import android.graphics.Color;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Original notification layout, adapted to the game overlay (no focus-stealing popup). */
final class NotificationGui implements ServerGuiManager.Screen {
    private static final int MAX_VISIBLE = 4, MAX_QUEUE = 32;
    private static final Pattern COLORS = Pattern.compile("\\{([0-9a-fA-F]{6})\\}");
    private final Samp activity;
    private final FrameLayout root;
    private final ServerGuiManager manager;
    private final ArrayDeque<Item> waiting = new ArrayDeque<>();
    private final ArrayList<Item> visible = new ArrayList<>();
    private LinearLayout stack;
    private static final class Item {
        int type, duration, id, subId;
        String caption, button;
        View view;
        CountDownTimer timer;
        boolean closed;
    }
    NotificationGui(Samp activity, FrameLayout root, ServerGuiManager manager) {
        this.activity = activity; this.root = root; this.manager = manager;
    }
    private int dp(float value) { return Math.round(value * activity.getResources().getDisplayMetrics().density); }
    private void ensureStack() {
        if (stack != null) return;
        stack = new LinearLayout(activity);
        stack.setOrientation(LinearLayout.VERTICAL);
        stack.setGravity(Gravity.CENTER_HORIZONTAL | Gravity.BOTTOM);
        stack.setFocusable(false); stack.setClickable(false);
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        lp.bottomMargin = dp(12);
        root.addView(stack, lp);
    }
    @Override public void show(JSONObject data) {
        int type = data.optInt("t", -1);
        // Type 6 in the reference is a device-information request, not a visible notification.
        if (type < 0 || type > 6 || waiting.size() >= MAX_QUEUE) return;
        Item item = new Item(); item.type = type;
        int duration = data.optInt("d", 5);
        item.duration = duration == -1 ? -1 : Math.max(1, Math.min(120, duration));
        item.id = data.optInt("s", -1); item.subId = data.optInt("b", -1);
        item.caption = data.optString("i", ""); item.button = data.optString("k", "");
        if (item.caption.length() > 512) item.caption = item.caption.substring(0, 512);
        if (item.button.length() > 48) item.button = item.button.substring(0, 48);
        if (item.button.isEmpty()) item.button = "Продолжить";
        waiting.addLast(item); drain();
    }
    private void drain() {
        while (visible.size() < MAX_VISIBLE && !waiting.isEmpty()) {
            ensureStack(); Item item = waiting.removeFirst();
            // Wire IDs from Server V1.2 are NOT the LR design IDs.
            final boolean interactive = item.type == 4 || item.type == 5;
            final int layout;
            switch (item.type) {
                case 0: layout = R.layout.lr_notification_money_minus; break;
                case 1: layout = R.layout.lr_notification_money_plus; break;
                case 2: layout = R.layout.lr_notification_error; break;
                case 3: layout = R.layout.lr_notification_success; break;
                case 6: layout = R.layout.lr_notification_info; break;
                default: layout = R.layout.lr_notification_offer; break;
            }
            View view = activity.getLayoutInflater().inflate(layout, stack, false);
            item.view = view;
            view.setFocusable(false);
            ProgressBar progress;
            if (interactive) {
                TextView title = view.findViewById(R.id.lr_not_offer_title);
                TextView text = view.findViewById(R.id.lr_not_offer_text);
                TextView accept = view.findViewById(R.id.lr_not_offer_accept);
                TextView decline = view.findViewById(R.id.lr_not_offer_decline);
                progress = view.findViewById(R.id.lr_not_offer_progress);
                title.setText("Предложение");
                text.setText(colored(item.caption));
                accept.setText(item.type == 4 ? "Продолжить" : colored(item.button));
                accept.setFocusable(false);
                decline.setFocusable(false);
                accept.setOnClickListener(v -> finish(item, 0));
                decline.setOnClickListener(v -> finish(item, 1));
            } else {
                TextView text = view.findViewById(R.id.lr_not_caption);
                progress = view.findViewById(R.id.lr_not_progress);
                text.setText(colored(item.caption));
                view.setOnClickListener(v -> finish(item, 1));
            }
            int screenWidth = root.getWidth() > 0 ? root.getWidth() : activity.getResources().getDisplayMetrics().widthPixels;
            int cardWidth = Math.min(dp(280), Math.max(dp(220), (int)(screenWidth * .52f)));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(cardWidth, interactive ? -2 : dp(40));
            lp.topMargin = dp(6);
            // Original order: first item at the bottom, newer ones above it.
            stack.addView(view, 0, lp); visible.add(item); stack.bringToFront();
            view.setAlpha(0f); view.setTranslationY(dp(8));
            view.animate().alpha(1f).translationY(0f).setDuration(180).start();
            if (item.duration == -1) { progress.setVisibility(View.INVISIBLE); continue; }
            int total = item.duration * 1000;
            progress.setMax(total); progress.setProgress(total);
            item.timer = new CountDownTimer(total, 50) {
                @Override public void onTick(long remaining) { progress.setProgress((int)remaining); }
                @Override public void onFinish() { progress.setProgress(0); finish(item, 1); }
            }.start();
        }
    }
    private void finish(Item item, int reason) {
        if (item.closed) return;
        item.closed = true;
        if (item.timer != null) item.timer.cancel();
        if (item.view != null) { item.view.animate().cancel(); if (stack != null) stack.removeView(item.view); }
        visible.remove(item);
        if (reason >= 0 && item.id != -1) {
            try {
                JSONObject response = new JSONObject();
                response.put("c", 13); response.put("t", reason); response.put("s", item.id); response.put("b", item.subId);
                manager.send(13, response);
            } catch (Exception ignored) { }
        }
        drain();
    }
    @Override public void update(JSONObject data) { }
    @Override public void close(JSONObject data) {
        if (!data.has("s") && !data.has("b")) { reset(); return; }
        int id = data.optInt("s", -1), sub = data.optInt("b", -1);
        java.util.Iterator<Item> it = waiting.iterator();
        while (it.hasNext()) { Item item = it.next(); if ((!data.has("s") || item.id == id) && (!data.has("b") || item.subId == sub)) it.remove(); }
        for (Item item : new ArrayList<>(visible))
            if ((!data.has("s") || item.id == id) && (!data.has("b") || item.subId == sub)) finish(item, -1);
    }
    @Override public void reset() {
        waiting.clear();
        for (Item item : new ArrayList<>(visible)) finish(item, -1);
        if (stack != null) { root.removeView(stack); stack = null; }
    }
    private CharSequence colored(String s) {
        SpannableStringBuilder result = new SpannableStringBuilder();
        Matcher matcher = COLORS.matcher(s); int start = 0, color = Color.WHITE;
        while (matcher.find()) {
            int from = result.length(); result.append(s.substring(start, matcher.start()));
            if (result.length() > from) result.setSpan(new ForegroundColorSpan(color), from, result.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
            color = Color.parseColor("#" + matcher.group(1)); start = matcher.end();
        }
        int from = result.length(); result.append(s.substring(start));
        if (result.length() > from) result.setSpan(new ForegroundColorSpan(color), from, result.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        return result;
    }
}
