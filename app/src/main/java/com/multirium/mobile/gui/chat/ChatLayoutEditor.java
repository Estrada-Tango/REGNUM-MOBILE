package com.multirium.mobile.gui.chat;

import android.app.Activity;
import android.app.Dialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.TextView;
import androidx.core.content.res.ResourcesCompat;
import androidx.recyclerview.widget.RecyclerView;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import java.util.Locale;

/** LR-style live-scene editor. Draft geometry is never applied until the user confirms. */
public final class ChatLayoutEditor {
    private final Activity activity;
    private final Chat chat;
    private final SharedPreferences prefs;
    private final Dialog dialog;
    private final FrameLayout root, frame;
    private final View dragSurface, safeArea;
    private final TextView apply, reset, hint;
    private final ImageView grip, close, arrow;
    private ChatPlacement draft, saved, start;
    private RecyclerView preview;
    private int previewHeight = -1;
    private int pointerId = -1;
    private float startX, startY;
    private boolean resize;

    public static void show(Activity activity, View settingsRoot, Runnable onClose) {
        Samp game = Samp.getInstance();
        if (activity.isFinishing() || activity.isDestroyed() || game == null || game.mChat == null) return;
        new ChatLayoutEditor(activity, game.mChat).open(settingsRoot, onClose);
    }
    private ChatLayoutEditor(Activity activity, Chat chat) {
        this.activity = activity; this.chat = chat;
        prefs = activity.getSharedPreferences("lr_chat_settings", Context.MODE_PRIVATE);
        draft = saved = ChatPlacement.read(prefs);
        dialog = new Dialog(activity);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        root = new FrameLayout(activity);
        root.setLayoutDirection(View.LAYOUT_DIRECTION_LTR);
        root.setBackgroundColor(0xA019202D);
        root.setClickable(true);
        safeArea = new View(activity);
        android.graphics.drawable.GradientDrawable safeBorder = new android.graphics.drawable.GradientDrawable();
        safeBorder.setColor(0x0873B6C0);
        safeBorder.setStroke(Math.max(1, Math.round(activity.getResources().getDisplayMetrics().density)), 0x557FC5CF);
        safeArea.setBackground(safeBorder);
        safeArea.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        root.addView(safeArea, lp());
        frame = new FrameLayout(activity);
        frame.setBackgroundResource(R.drawable.lr_editor_frame_bg);
        frame.setForeground(ResourcesCompat.getDrawable(activity.getResources(), R.drawable.lr_editor_frame_border, activity.getTheme()));
        root.addView(frame, lp());
        dragSurface = new View(activity);
        dragSurface.setClickable(true);
        dragSurface.setContentDescription("Перетащите чат в нужное место");
        frame.addView(dragSurface, new FrameLayout.LayoutParams(-1,-1));
        dragSurface.setOnTouchListener((v,e) -> gesture(e,false));
        grip = icon(R.drawable.lr_editor_resize_icon, R.drawable.lr_editor_grip_bg, "Изменить ширину и высоту чата");
        frame.addView(grip, lp());
        grip.setOnTouchListener((v,e) -> gesture(e,true));
        arrow = icon(R.drawable.lr_chat_arrow, 0, "Предпросмотр кнопки сворачивания");
        arrow.setRotation(180f); arrow.setClickable(false); arrow.setFocusable(false);
        root.addView(arrow, lp());
        close = icon(R.drawable.lr_editor_close_icon, R.drawable.lr_editor_round_bg, "Закрыть редактор");
        root.addView(close, lp()); close.setOnClickListener(v -> dialog.dismiss());
        apply = button("ПРИМЕНИТЬ"); reset = button("ПО УМОЛЧАНИЮ");
        root.addView(apply, lp()); root.addView(reset, lp());
        hint = new TextView(activity);
        hint.setTextColor(0xFFE5F4F5); hint.setGravity(Gravity.CENTER);
        hint.setTypeface(ResourcesCompat.getFont(activity,R.font.manrope_bold));
        hint.setIncludeFontPadding(false); hint.setMaxLines(1);
        root.addView(hint, lp());
        reset.setOnClickListener(v -> { draft = ChatPlacement.defaults(); update(); });
        apply.setOnClickListener(v -> { draft.save(prefs); saved = draft; update(); });
        root.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) -> {
            if (r-l != or-ol || b-t != ob-ot || preview == null) update();
        });
        dialog.setContentView(root);
    }
    private void open(View settingsRoot, Runnable onClose) {
        Window w = dialog.getWindow();
        if (w == null) return;
        final int priorSettings = settingsRoot.getVisibility();
        final int priorChat = chat.binding.getRoot().getVisibility();
        dialog.setOnDismissListener(d -> {
            if (!activity.isDestroyed()) {
                if (chat.binding.getRoot().isAttachedToWindow()) chat.binding.getRoot().setVisibility(priorChat);
                if (settingsRoot.isAttachedToWindow()) {
                    settingsRoot.setVisibility(priorSettings);
                    if (onClose != null) onClose.run();
                }
            }
        });
        dialog.setCanceledOnTouchOutside(false);
        w.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        w.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        w.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_FULLSCREEN);
        w.getDecorView().setSystemUiVisibility(activity.getWindow().getDecorView().getSystemUiVisibility());
        try {
            dialog.show(); w.setLayout(-1,-1);
            w.clearFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_DIM_BEHIND);
            settingsRoot.setVisibility(View.GONE);
            // Avoid a duplicate behind the editor; no change to native chat visibility or history.
            chat.binding.getRoot().setVisibility(View.INVISIBLE);
        } catch (WindowManager.BadTokenException e) {
            settingsRoot.setVisibility(priorSettings); chat.binding.getRoot().setVisibility(priorChat);
        }
    }
    private boolean gesture(MotionEvent e, boolean handle) {
        switch (e.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                if (root.getWidth() <= 0 || root.getHeight() <= 0) return false;
                pointerId = e.getPointerId(0); startX = e.getRawX(); startY = e.getRawY();
                start = draft; resize = handle; return true;
            case MotionEvent.ACTION_MOVE:
                if (start == null || e.findPointerIndex(pointerId) != 0) return true;
                float dx = (e.getRawX()-startX)/root.getWidth();
                float dy = (e.getRawY()-startY)/root.getHeight();
                if (resize) {
                    float width = Math.min(start.width + dx, ChatPlacement.RIGHT_LIMIT-start.x);
                    int height = ChatPlacement.heightFromFraction(Math.min(ChatPlacement.heightFraction(start.height)+dy,
                            ChatPlacement.BOTTOM_LIMIT-start.y));
                    draft = new ChatPlacement(start.x,start.y,width,height);
                } else draft = new ChatPlacement(start.x+dx,start.y+dy,start.width,start.height);
                update(); return true;
            case MotionEvent.ACTION_POINTER_UP:
                if (e.getPointerId(e.getActionIndex()) == pointerId) { start = null; pointerId = -1; }
                return true;
            case MotionEvent.ACTION_UP:
                start = null; pointerId = -1; update(); return true;
            case MotionEvent.ACTION_CANCEL:
                if (start != null) draft = start;
                start = null; pointerId = -1; update(); return true;
            default: return true;
        }
    }
    private void update() {
        int sw = root.getWidth(), sh = root.getHeight();
        if (sw <= 0 || sh <= 0) return;
        if (preview == null || previewHeight != sh) {
            if (preview != null) frame.removeView(preview);
            preview = chat.createEditorPreview(sh); previewHeight = sh;
            frame.addView(preview,0,new FrameLayout.LayoutParams(-1,-1));
        }
        int left = Math.round(sw*ChatPlacement.LEFT_LIMIT), top = Math.round(sh*ChatPlacement.TOP_LIMIT);
        place(safeArea,left,top,Math.round(sw*ChatPlacement.RIGHT_LIMIT)-left,Math.round(sh*ChatPlacement.BOTTOM_LIMIT)-top);
        int x = Math.round(sw*draft.x), y = Math.round(sh*draft.y);
        int width = Math.round(sw*draft.width), height = Math.round(sh*ChatPlacement.heightFraction(draft.height));
        place(frame,x,y,width,height);
        int size = Math.max(1,Math.round(sh*.052f)), gap = Math.max(2,Math.round(sh*.01f));
        place(grip,Math.max(0,width-size),Math.max(0,height-size),size,size);
        // Use the real chat arrow's inflated layout parameters. SDP resources can
        // belong to a dependency and need not be exposed in the app's R.dimen.
        android.view.ViewGroup.LayoutParams arrowParams = chat.binding.hideChat.getLayoutParams();
        float density = activity.getResources().getDisplayMetrics().density;
        int arrowWidth = arrowParams != null && arrowParams.width > 0
                ? arrowParams.width : Math.max(1, Math.round(16f * density));
        int arrowHeight = arrowParams != null && arrowParams.height > 0
                ? arrowParams.height : Math.max(1, Math.round(16f * density));
        int arrowGap = arrowParams instanceof android.view.ViewGroup.MarginLayoutParams
                ? Math.max(0, ((android.view.ViewGroup.MarginLayoutParams) arrowParams).getMarginStart())
                : Math.max(0, Math.round(4f * density));
        place(arrow,x+width+arrowGap,y,arrowWidth,arrowHeight);
        place(close,sw-size-gap,gap,size,size);
        int bw = Math.round(sh*.25f), bh = Math.round(sh*.048f);
        int bottom = sh-gap-bh;
        int center = sw/2;
        place(apply,center+gap/2,bottom,bw,bh);
        place(reset,center-gap/2-bw,bottom,bw,bh);
        place(hint,0,bottom-Math.round(sh*.044f),sw,Math.round(sh*.04f));
        hint.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX,sh*.021f);
        hint.setText(String.format(Locale.ROOT,"Перетащите чат в выделенной зоне • угол — размер   |   Ширина %d%%  ·  Высота %d%%",
                Math.round(draft.width*100), Math.round(ChatPlacement.heightFraction(draft.height)*100)));
        boolean changed = !draft.sameAs(saved);
        apply.setEnabled(changed); apply.setAlpha(changed ? 1f : .78f);
        apply.setText(changed ? "ПРИМЕНИТЬ" : "✓ СОХРАНЕНО");
    }
    private TextView button(String label) {
        TextView v = new TextView(activity); v.setText(label); v.setTextColor(Color.WHITE);
        v.setGravity(Gravity.CENTER); v.setIncludeFontPadding(false); v.setSingleLine(true);
        v.setTypeface(ResourcesCompat.getFont(activity,R.font.manrope_bold));
        v.setBackgroundResource(R.drawable.lr_editor_button_bg);
        v.setAutoSizeTextTypeUniformWithConfiguration(7,14,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        v.setClickable(true); v.setFocusable(true); return v;
    }
    private ImageView icon(int drawable,int bg,String label) {
        ImageView v = new ImageView(activity); v.setImageResource(drawable);
        if(bg != 0) v.setBackgroundResource(bg);
        v.setScaleType(ImageView.ScaleType.CENTER_INSIDE); v.setContentDescription(label);
        v.setClickable(true); v.setFocusable(true); return v;
    }
    private static FrameLayout.LayoutParams lp() { return new FrameLayout.LayoutParams(1,1,Gravity.TOP|Gravity.LEFT); }
    private static void place(View v,int x,int y,int w,int h) {
        FrameLayout.LayoutParams p = (FrameLayout.LayoutParams)v.getLayoutParams();
        if(p.leftMargin==x && p.topMargin==y && p.width==w && p.height==h) return;
        p.gravity=Gravity.TOP|Gravity.LEFT; p.leftMargin=x; p.topMargin=y;
        p.width=Math.max(1,w); p.height=Math.max(1,h); v.setLayoutParams(p);
    }
}
