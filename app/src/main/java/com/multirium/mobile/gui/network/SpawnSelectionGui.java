package com.multirium.mobile.gui.network;

import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.TextView;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
import java.util.ArrayList;

/** LR-inspired spawn selection, using extracted choose_spawn assets. */
final class SpawnSelectionGui implements ServerGuiManager.Screen {
    private final Samp activity;
    private final FrameLayout root;
    private final ServerGuiManager manager;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private FrameLayout overlay;
    private Stage stage;
    private int selected, session;
    private boolean submitting;
    private final boolean[] allowed = new boolean[5];
    private final ImageView[] icons = new ImageView[5];
    private final TextView[] labels = new TextView[5];
    private ImageView apply;
    private TextView applyLabel;
    private final String[] keys = {"organization", "station", "last_position", "garage", "house"};
    private final String[] names = {"Организация", "Вокзал", "Место выхода", "Гараж", "Дом"};
    private final int[] normal = {R.drawable.lr46_organization, R.drawable.lr46_station, R.drawable.lr46_exit_point, R.drawable.lr46_garage, R.drawable.lr46_house};
    private final int[] active = {R.drawable.lr46_organization_active, R.drawable.lr46_station_active, R.drawable.lr46_exit_point_active, R.drawable.lr46_garage_active, R.drawable.lr46_house_active};
    private final Runnable unlock = () -> { submitting = false; if (overlay != null) refresh(); };
    SpawnSelectionGui(Samp activity, FrameLayout root, ServerGuiManager manager) {
        this.activity = activity; this.root = root; this.manager = manager;
    }
    @Override public void show(JSONObject data) {
        reset();
        session = data.optInt("session", 0);
        readOptions(data);
        overlay = new FrameLayout(activity);
        overlay.setBackgroundColor(Color.rgb(5, 32, 38));
        overlay.setClickable(true); // intercept game touches
        ImageView background = new ImageView(activity);
        background.setImageResource(R.drawable.lr46_choose_spawn_bg);
        background.setScaleType(ImageView.ScaleType.CENTER_CROP);
        overlay.addView(background, new FrameLayout.LayoutParams(-1, -1));
        stage = new Stage();
        overlay.addView(stage, new FrameLayout.LayoutParams(-1, -1));
        int[] ix = {256,191,256,1437,1502};
        int[] iy = {161,327,493,161,327};
        int[] lx = {404,340,404,1291,1382};
        int[] lw = {190,135,210,130,110};
        for (int i=0; i<5; i++) {
            final int option = i;
            icons[i] = image(normal[i], names[i]);
            labels[i] = label(names[i], 25, false);
            stage.place(icons[i], ix[i], iy[i], 130, 148, 0);
            stage.place(labels[i], lx[i], iy[i]+48, lw[i], 52, 25);
            icons[i].setOnClickListener(v -> select(option));
            labels[i].setOnClickListener(v -> select(option));
        }
        TextView title = label("ВЫБЕРИТЕ\nМЕСТО СПАВНА", 52, true);
        title.setBackgroundColor(Color.TRANSPARENT);
        title.setShadowLayer(3f, 1f, 2f, Color.BLACK);
        stage.place(title, 650, 320, 522, 148, 52);
        ImageView logo = image(R.drawable.lr46_logotype, "LIVE RUSSIA");
        stage.place(logo, 827, 612, 168, 81, 0);
        apply = image(R.drawable.lr46_apply, "Выбрать место спавна");
        applyLabel = label("Выбрать", 25, false);
        stage.place(apply, 1437, 493, 130, 148, 0);
        stage.place(applyLabel, 1272, 541, 146, 52, 25);
        apply.setOnClickListener(v -> submit());
        applyLabel.setOnClickListener(v -> submit());
        root.addView(overlay, new FrameLayout.LayoutParams(-1,-1));
        overlay.bringToFront(); refresh();
    }
    private ImageView image(int drawable, String description) {
        ImageView v = new ImageView(activity); v.setImageResource(drawable);
        v.setScaleType(ImageView.ScaleType.FIT_CENTER); v.setContentDescription(description); return v;
    }
    private TextView label(String text, int size, boolean title) {
        TextView v = new TextView(activity); v.setText(text); v.setGravity(Gravity.CENTER);
        v.setIncludeFontPadding(false); v.setTextColor(Color.WHITE);
        v.setTypeface(Typeface.create("sans-serif", title ? Typeface.BOLD : Typeface.NORMAL));
        v.setTextSize(TypedValue.COMPLEX_UNIT_PX, size);
        if (!title) { GradientDrawable bg = new GradientDrawable(); bg.setColor(0x334D7C83); bg.setCornerRadius(8f); v.setBackground(bg); }
        return v;
    }
    private void readOptions(JSONObject data) {
        for (int i=0; i<5; i++) allowed[i] = data.optBoolean(keys[i], data.optInt(keys[i], 0) == 1);
        if (selected < 1 || selected > 5 || !allowed[selected-1]) {
            selected = allowed[1] ? 2 : 0;
            if (selected == 0) for (int i=0; i<5; i++) if (allowed[i]) { selected=i+1; break; }
        }
    }
    private void select(int option) { if (!submitting && allowed[option]) { selected=option+1; refresh(); } }
    private void refresh() {
        for (int i=0; i<5; i++) {
            boolean enabled=allowed[i] && !submitting;
            icons[i].setImageResource(selected==i+1 && allowed[i] ? active[i] : normal[i]);
            icons[i].setAlpha(allowed[i] ? 1f : .4f); labels[i].setAlpha(allowed[i] ? 1f : .45f);
            icons[i].setEnabled(enabled); labels[i].setEnabled(enabled);
        }
        boolean ready = selected>0 && allowed[selected-1] && !submitting;
        apply.setImageResource(ready ? R.drawable.lr46_apply_active : R.drawable.lr46_apply);
        apply.setAlpha(ready ? 1f : .45f); applyLabel.setAlpha(ready ? 1f : .45f);
        applyLabel.setText(submitting ? "Ожидание…" : "Выбрать");
        apply.setEnabled(ready); applyLabel.setEnabled(ready);
    }
    private void submit() {
        if (submitting || selected<1 || selected>5 || !allowed[selected-1]) return;
        try {
            JSONObject packet = new JSONObject(); packet.put("spawnId", selected); packet.put("session", session);
            submitting=true; refresh(); manager.send(50, packet);
            handler.removeCallbacks(unlock); handler.postDelayed(unlock, 4000);
        } catch (Exception e) { submitting=false; refresh(); }
    }
    @Override public void update(JSONObject data) { if (overlay!=null) { readOptions(data); refresh(); } }
    @Override public void close(JSONObject data) { if (!data.has("session") || data.optInt("session") == session) reset(); }
    @Override public void reset() {
        handler.removeCallbacks(unlock); submitting=false; selected=0;
        if (overlay!=null) { root.removeView(overlay); overlay=null; stage=null; }
    }
    /** Fixed reference composition, scaled uniformly and centered in the actual screen. */
    private final class Stage extends ViewGroup {
        private final ArrayList<int[]> positions = new ArrayList<>();
        private float scale=1f;
        Stage() { super(activity); }
        void place(View view, int x, int y, int width, int height, int textSize) { positions.add(new int[]{x,y,width,height,textSize}); addView(view); }
        @Override protected void onMeasure(int ws,int hs) {
            int width=MeasureSpec.getSize(ws), height=MeasureSpec.getSize(hs);
            setMeasuredDimension(width,height); scale=Math.min(width/1822f,height/800f);
            for (int i=0;i<getChildCount();i++) {
                int[] p=positions.get(i); View v=getChildAt(i);
                if (p[4]>0 && v instanceof TextView) {
                    TextView text=(TextView)v; float size=Math.max(1,p[4]*scale);
                    if (Math.abs(text.getTextSize()-size)>.1f) text.setTextSize(TypedValue.COMPLEX_UNIT_PX,size);
                    if (text.getBackground() instanceof GradientDrawable) ((GradientDrawable)text.getBackground()).setCornerRadius(10*scale);
                }
                v.measure(MeasureSpec.makeMeasureSpec(Math.max(1,Math.round(p[2]*scale)),MeasureSpec.EXACTLY),MeasureSpec.makeMeasureSpec(Math.max(1,Math.round(p[3]*scale)),MeasureSpec.EXACTLY));
            }
        }
        @Override protected void onLayout(boolean changed,int l,int t,int r,int b) {
            float ox=(r-l-1822*scale)/2, oy=(b-t-800*scale)/2;
            for (int i=0;i<getChildCount();i++) { int[] p=positions.get(i); View v=getChildAt(i); int x=Math.round(ox+p[0]*scale), y=Math.round(oy+p[1]*scale); v.layout(x,y,x+v.getMeasuredWidth(),y+v.getMeasuredHeight()); }
        }
    }
}
