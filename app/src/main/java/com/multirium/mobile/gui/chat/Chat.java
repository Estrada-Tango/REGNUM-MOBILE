package com.multirium.mobile.gui.chat;

import static com.multirium.mobile.gui.main_menu.utils.SettingMenuUtil.getValueSetting;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.SharedPreferences;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.Editable;
import android.text.TextWatcher;
import android.widget.EditText;
import android.widget.LinearLayout;
import androidx.core.content.res.ResourcesCompat;
import com.multirium.mobile.gui.keyboard.CommandInfo;
import com.multirium.mobile.gui.keyboard.StaticServerCommands;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;
import org.json.JSONArray;
import android.content.Context;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.util.TypedValue;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.TextView;
import androidx.constraintlayout.widget.ConstraintLayout;
import androidx.recyclerview.widget.LinearLayoutManager;
import androidx.recyclerview.widget.RecyclerView;
import com.joom.paranoid.Obfuscate;
import com.multirium.mobile.R;
import com.multirium.mobile.core.Samp;
import com.multirium.mobile.gui.keyboard.SAMPKeyboard;
import com.multirium.mobile.gui.main_menu.obj.SettingCategory;
import com.multirium.mobile.databinding.ChatBinding;
import org.jetbrains.annotations.NotNull;
import java.nio.charset.Charset;
import java.util.ArrayList;
import java.util.List;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import kotlin.Unit;

@Obfuscate
public class Chat {
    private final Activity activity;
    public boolean isShow;
    native void nativeInit();
    public native void nativeSendChatMessage(byte[] str);
    public ChatBinding binding;
    public ViewGroup viewGroup = null;
    ChatAdapter chatadapter;
    private final ArrayList<Message> chat_lines = new ArrayList<>();
    private SAMPKeyboard sampKeyboard;
    private boolean bShowKeyboard = false;
    private boolean collapsed = false;
    private boolean nativeVisible = true;
    private int keyboardType = 0;
    private int designHeight = 0, designWidth = 0;
    private float textPixels = 14f;
    private final SharedPreferences chatPrefs;
    private final BinderGui binder;
    private final Typeface visby;
    private final Typeface alternateFont;
    private final ArrayList<String> inputHistory = new ArrayList<>();
    private int historyIndex = -1;
    private String historyDraft = "";
    private final SharedPreferences.OnSharedPreferenceChangeListener preferenceListener;
    private static final int MAX_MESSAGES = 120;
    private static final Pattern COLOR = Pattern.compile("\\{([0-9a-fA-F]{6})\\}");
    private static final Charset CP1251 = Charset.forName("windows-1251");

    public Chat(Activity activity) {
        this.activity = activity;
        chatPrefs = activity.getSharedPreferences("lr_chat_settings", Context.MODE_PRIVATE);
        binder = new BinderGui(activity, chatPrefs, this::sendMessage);
        visby = ResourcesCompat.getFont(activity, R.font.visby_round_cf_extra_bold);
        Typeface fallback = ResourcesCompat.getFont(activity, R.font.manrope_semi_bold);
        alternateFont = fallback == null ? Typeface.create("sans-serif-medium", Typeface.NORMAL) : fallback;
        preferenceListener = (prefs, key) -> {
            if (key == null || key.startsWith("chat.")) activity.runOnUiThread(this::applyChatPreferences);
        };
        binding = ChatBinding.inflate(LayoutInflater.from(activity));
        viewGroup = binding.getRoot();
        Samp.getInstance().getBackUILayout().addView(viewGroup, -1, -1);
        LinearLayoutManager manager = new LinearLayoutManager(activity);
        manager.setStackFromEnd(true);
        binding.chatRecycler.setLayoutManager(manager);
        binding.chatRecycler.setItemAnimator(null);
        chatadapter = new ChatAdapter(activity, chat_lines);
        binding.chatRecycler.setAdapter(chatadapter);
        binding.hideChat.setOnClickListener(v -> { if (collapsed) showChat(); else hideChat(); });
        binding.chatInputLayout.setVisibility(View.GONE);
        binding.chatInput.setShowSoftInputOnFocus(false);
        setChatInputFocusable(false);
        binding.chatInput.setOnEditorActionListener((v, actionId, event) -> {
            if (actionId != EditorInfo.IME_ACTION_SEND) return false;
            sendInput();
            return true;
        });
        binding.lrChatSend.setOnClickListener(v -> sendInput());
        binding.chatUpButt.setOnClickListener(v -> navigateHistory(true));
        binding.chatDownButt.setOnClickListener(v -> navigateHistory(false));
        binding.lrChatBinder.setOnClickListener(v -> openBinder());
        binding.chatInput.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int start, int count, int after) { }
            public void onTextChanged(CharSequence s, int start, int before, int count) { updateSuggestions(s.toString()); }
            public void afterTextChanged(Editable s) { }
        });
        binding.getRoot().addOnAttachStateChangeListener(new View.OnAttachStateChangeListener() {
            public void onViewAttachedToWindow(View v) { chatPrefs.registerOnSharedPreferenceChangeListener(preferenceListener); applyChatPreferences(); }
            public void onViewDetachedFromWindow(View v) { chatPrefs.unregisterOnSharedPreferenceChangeListener(preferenceListener); }
        });
        if (binding.getRoot().isAttachedToWindow()) chatPrefs.registerOnSharedPreferenceChangeListener(preferenceListener);
        binding.getRoot().addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) -> {
            int width = r-l, height = b-t;
            if (width <= 0 || height <= 0) return;
            // Do not shrink chat text when the system keyboard resizes the game window.
            if (width != designWidth) { designWidth = width; designHeight = height; }
            else if (!bShowKeyboard || height > designHeight) designHeight = height;
            updateGeometry();
        });
        initKeyboard();
        applyChatPreferences();
        refreshVisibility();
        // Register native callbacks only after adapter and keyboard initialization.
        nativeInit();
    }

    private void updateGeometry() {
        if (designHeight <= 0) return;
        ChatPlacement placement = ChatPlacement.read(chatPrefs);
        ConstraintLayout.LayoutParams box = (ConstraintLayout.LayoutParams) binding.chatBox.getLayoutParams();
        if (Math.abs(box.matchConstraintPercentWidth - placement.width) > .0001f) {
            box.matchConstraintPercentWidth = placement.width;
            binding.chatBox.setLayoutParams(box);
        }
        int viewportHeight = binding.getRoot().getHeight();
        if (viewportHeight <= 0) viewportHeight = designHeight;
        float availableHeight = Math.min(designHeight, viewportHeight);
        boolean customKeyboard = bShowKeyboard && keyboardType == 1;
        float visibleHeight = customKeyboard ? placement.keyboardHeightFraction() : ChatPlacement.heightFraction(placement.height);
        float visibleY = customKeyboard ? placement.keyboardY() : placement.y;
        int h = Math.max(1, Math.round(availableHeight * visibleHeight));
        // Position is always relative to the visible viewport (including IME resize).
        updateGuide(binding.lrChatLeft, placement.x);
        updateGuide(binding.lrChatTop, visibleY);
        ViewGroup.LayoutParams lp = binding.chatFadeBox.getLayoutParams();
        if (lp.height != h) { lp.height = h; binding.chatFadeBox.setLayoutParams(lp); }
        float next = Math.max(8f, designHeight * .0275f * pref("chat.fontSize", 10, 5, 20) / 10f);
        if (Math.abs(textPixels-next) > .1f) {
            textPixels = next;
            binding.chatInput.setTextSize(TypedValue.COMPLEX_UNIT_PX, textPixels);
            chatadapter.notifyDataSetChanged();
        }
    }

    private static void updateGuide(View guide, float percent) {
        ConstraintLayout.LayoutParams lp = (ConstraintLayout.LayoutParams) guide.getLayoutParams();
        if (Math.abs(lp.guidePercent - percent) > .0001f) {
            lp.guidePercent = percent;
            guide.setLayoutParams(lp);
        }
    }

    /** A non-interactive preview with the same adapter, colors, font and rows as live chat. */
    RecyclerView createEditorPreview(int viewportHeight) {
        RecyclerView preview = new RecyclerView(activity) {
            @Override public boolean onInterceptTouchEvent(android.view.MotionEvent event) { return true; }
            @Override public boolean onTouchEvent(android.view.MotionEvent event) { return true; }
        };
        LinearLayoutManager layout = new LinearLayoutManager(activity);
        layout.setStackFromEnd(true);
        preview.setLayoutManager(layout);
        preview.setItemAnimator(null);
        preview.setOverScrollMode(View.OVER_SCROLL_NEVER);
        preview.setVerticalScrollBarEnabled(false);
        preview.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        ArrayList<Message> sample = new ArrayList<>();
        if (!chat_lines.isEmpty()) {
            for (int i = Math.max(0, chat_lines.size()-12); i < chat_lines.size(); i++) sample.add(chat_lines.get(i));
        } else {
            sample.add(parse("Добро пожаловать на {F4D34D}MULTIRIUM", 0xFFFFFFFF));
            sample.add(parse("Вы успешно подключились к серверу.", 0xFFFFAC26));
            sample.add(parse("Настройте интерфейс под себя.", 0xFF36A9D8));
            sample.add(parse("Приятной игры!", 0xFFFFFFFF));
        }
        float px = Math.max(8f, viewportHeight * .0275f * pref("chat.fontSize", 10, 5, 20) / 10f);
        preview.setAdapter(new ChatAdapter(activity, sample, px));
        return preview;
    }

    private void initKeyboard() {
        sampKeyboard = new SAMPKeyboard(null);
        sampKeyboard.setOnDismiss(() -> toggleKeyboard(false));
        sampKeyboard.getBinding().lrKeyboardBinder.setVisibility(View.VISIBLE);
        sampKeyboard.getBinding().lrKeyboardBinder.setOnClickListener(v -> openBinder());

        ViewGroup keyboardView = sampKeyboard.getBinding().getRoot();
        @SuppressLint("ResourceType") ViewGroup rootContent = activity.findViewById(16908290);

        float maxElevation = 0f;
        for (int i = 0; i < rootContent.getChildCount(); i++) {
            float e = rootContent.getChildAt(i).getElevation();
            if (e > maxElevation) maxElevation = e;
        }
        keyboardView.setElevation(maxElevation + 1.0f);

        if (rootContent.indexOfChild(keyboardView) == -1) {
            rootContent.addView(keyboardView, new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT
            ));
        }

        sampKeyboard.onClickEnter = new kotlin.jvm.functions.Function0<Unit>() {
            @Override
            public Unit invoke() {
                String text = sampKeyboard.getBinding().keyboardInput.getText().toString();
                sampKeyboard.clear();
                toggleKeyboard(false);

                sendMessage(text);
                return Unit.INSTANCE;
            }
        };
    }


    private void sendMessage(String message) {
        if (message == null || message.trim().isEmpty()) return;
        if (inputHistory.isEmpty() || !message.equals(inputHistory.get(0))) inputHistory.add(0, message);
        if (inputHistory.size() > 60) inputHistory.remove(inputHistory.size()-1);
        historyIndex = -1;
        historyDraft = "";
        if (message.trim().equalsIgnoreCase("/binder")) { openBinder(); return; }
        if (message.trim().equalsIgnoreCase("/tab") && activity instanceof Samp) { ((Samp)activity).toggleTab(); return; }
        if (message.trim().equalsIgnoreCase("/music") && activity instanceof Samp) { ((Samp)activity).toggleMusicPlayer(); return; }
        nativeSendChatMessage(message.getBytes(CP1251));
    }
    private void sendInput() {
        String text = binding.chatInput.getText().toString();
        toggleKeyboard(false);
        sendMessage(text);
    }
    private void refreshVisibility() {
        // Keep the container's constraints and button anchor when the chat is collapsed.
        binding.chatFadeBox.setVisibility(nativeVisible && !collapsed ? View.VISIBLE : View.INVISIBLE);
        binding.hideChat.setVisibility(nativeVisible ? View.VISIBLE : View.INVISIBLE);
        binding.hideChat.setRotation(collapsed ? 0f : 180f);
        binding.hideChat.setContentDescription(collapsed ? "Развернуть чат" : "Свернуть чат");
        isShow = nativeVisible && !collapsed;
    }
    public void hideChat() {
        activity.runOnUiThread(() -> { collapsed = true; toggleKeyboard(false); refreshVisibility(); });
    }
    public void showChat() {
        activity.runOnUiThread(() -> { collapsed = false; refreshVisibility(); });
    }
    public void ToggleChat(boolean toggle) {
        activity.runOnUiThread(() -> { nativeVisible = toggle; if (!toggle) toggleKeyboard(false); refreshVisibility(); });
    }
    public void AddChatMessage(String msg, int textcolor) {
        activity.runOnUiThread(() -> chatadapter.addItem(msg == null ? "" : msg, 0xFF000000 | (textcolor >>> 8)));
    }
    private void setChatInputFocusable(boolean active) {
        if (!active) {
            binding.chatInputLayout.setDescendantFocusability(ViewGroup.FOCUS_BLOCK_DESCENDANTS);
            binding.chatInput.setFocusableInTouchMode(false);
            binding.chatInput.setFocusable(false);
            binding.chatInput.setEnabled(false);
            binding.chatInput.clearFocus();
        } else {
            binding.chatInputLayout.setDescendantFocusability(ViewGroup.FOCUS_AFTER_DESCENDANTS);
            binding.chatInput.setEnabled(true);
            binding.chatInput.setFocusable(true);
            binding.chatInput.setFocusableInTouchMode(true);
        }
    }
    public void ToggleChatInput(boolean toggle) {
        activity.runOnUiThread(() -> {
            boolean active = toggle && bShowKeyboard && keyboardType == 2 && nativeVisible && !collapsed;
            setChatInputFocusable(active);
            binding.chatInputLayout.setVisibility(active ? View.VISIBLE : View.GONE);
            if (!active) { binding.chatInput.getText().clear(); binding.lrChatSuggestions.setVisibility(View.GONE); }
            else updateSuggestions(binding.chatInput.getText().toString());
        });
    }
    void toggleKeyboard(boolean toggle) {
        if (toggle && (!nativeVisible || collapsed)) return;
        if (!toggle) {
            boolean systemInputOwnedFocus = binding.chatInputLayout.hasFocus();
            bShowKeyboard = false;
            // Always disable the custom keyboard, even if state was reset by a native callback.
            if (sampKeyboard != null) sampKeyboard.setUIVisible(false);
            if (keyboardType == 2) {
                InputMethodManager imm = (InputMethodManager) activity.getSystemService(Context.INPUT_METHOD_SERVICE);
                if (imm != null) imm.hideSoftInputFromWindow(binding.chatInput.getWindowToken(), 0);
            }
            keyboardType = 0;
            binding.chatInput.setShowSoftInputOnFocus(false);
            ToggleChatInput(false);
            if (systemInputOwnedFocus) {
                View game = activity.findViewById(R.id.main_sv);
                if (game != null) game.requestFocus();
            }
            updateGeometry();
            return;
        }
        if (bShowKeyboard) return;
        keyboardType = getValueSetting(SettingCategory.PERSONALIZATION, "Выбор клавиатуры");
        if (keyboardType != 2) keyboardType = 1;
        bShowKeyboard = true;
        if (keyboardType == 1) {
            positionCustomKeyboard();
            updateGeometry();
            sampKeyboard.setUIVisible(true);
        } else {
            ToggleChatInput(true);
            binding.chatInput.setShowSoftInputOnFocus(true);
            binding.chatInput.requestFocus();
            binding.chatInput.post(() -> {
                if (!bShowKeyboard || keyboardType != 2) return;
                InputMethodManager imm = (InputMethodManager) activity.getSystemService(Context.INPUT_METHOD_SERVICE);
                if (imm != null) imm.showSoftInput(binding.chatInput, InputMethodManager.SHOW_IMPLICIT);
            });
        }
    }
    public void ChatClick() {
        activity.runOnUiThread(() -> {
            // The custom keyboard can close itself; its actual visibility is authoritative.
            if (keyboardType == 1 && sampKeyboard.getBinding().getRoot().getVisibility() != View.VISIBLE) bShowKeyboard = false;
            toggleKeyboard(!bShowKeyboard);
        });
    }

    private int pref(String key, int fallback, int min, int max) {
        return Math.max(min, Math.min(max, chatPrefs.getInt(key, fallback)));
    }
    private boolean isOutlineStyle() { return pref("chat.style", 0, 0, 1) == 0; }
    private Typeface chatTypeface() { return isOutlineStyle() ? visby : alternateFont; }
    private int timeMode() {
        return pref("chat.timeMode", chatPrefs.getBoolean("chat.messageTime", false) ? 1 : 0, 0, 2);
    }
    private void positionCustomKeyboard() {
        ChatPlacement placement = ChatPlacement.read(chatPrefs);
        sampKeyboard.setChatPlacement(placement.x, placement.keyboardY() + placement.keyboardHeightFraction() + .009f, placement.width);
    }
    private void applyChatPreferences() {
        binding.chatInput.setTypeface(visby);
        updateGeometry();
        chatadapter.notifyDataSetChanged();
        if (sampKeyboard != null) {
            if (bShowKeyboard && keyboardType == 1) positionCustomKeyboard();
            sampKeyboard.refreshChatSuggestions();
        }
        updateSuggestions(binding.chatInput.getText().toString());
    }
    private void navigateHistory(boolean previous) {
        if (previous && historyIndex < inputHistory.size()-1) {
            if (historyIndex == -1) historyDraft = binding.chatInput.getText().toString();
            historyIndex++;
        } else if (!previous && historyIndex >= 0) historyIndex--;
        else return;
        binding.chatInput.setText(historyIndex < 0 ? historyDraft : inputHistory.get(historyIndex));
        binding.chatInput.setSelection(binding.chatInput.length());
    }
    private void updateSuggestions(String text) {
        binding.lrChatSuggestionItems.removeAllViews();
        if (binding.chatInputLayout.getVisibility() != View.VISIBLE || !chatPrefs.getBoolean("chat.commandHelper", true) || !text.startsWith("/") || text.indexOf(' ') >= 0) {
            binding.lrChatSuggestions.setVisibility(View.GONE);
            return;
        }
        int count = 0;
        for (CommandInfo command : StaticServerCommands.INSTANCE.getStaticServerCommands()) {
            if (command.isAdmin() || !command.getName().toLowerCase(Locale.ROOT).startsWith(text.toLowerCase(Locale.ROOT))) continue;
            TextView chip = new TextView(activity);
            chip.setText(command.getName() + "  " + command.getProps());
            chip.setTextColor(0xFFFFFFFF);
            chip.setTypeface(visby);
            chip.setTextSize(TypedValue.COMPLEX_UNIT_PX, textPixels);
            int pad = Math.max(4, Math.round(textPixels * .45f));
            chip.setPadding(pad,pad,pad,pad);
            chip.setBackgroundResource(R.drawable.lr_chat_input_bg);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-2,-2);
            lp.rightMargin = pad;
            binding.lrChatSuggestionItems.addView(chip, lp);
            chip.setOnClickListener(v -> { binding.chatInput.setText(command.getName() + " "); binding.chatInput.setSelection(binding.chatInput.length()); });
            if (++count >= 12) break;
        }
        binding.lrChatSuggestions.setVisibility(count > 0 ? View.VISIBLE : View.GONE);
    }
    private void openBinder() {
        if (!nativeVisible || activity.isFinishing()) return;
        toggleKeyboard(false);
        binder.open();
    }
    public void resetBinder() { binder.reset(); }

    private static final class Message {
        final Spanned text;
        final int color;
        final String time = new SimpleDateFormat("HH:mm:ss", Locale.getDefault()).format(new Date());
        boolean animate;
        Message(Spanned text, int color) { this.text = text; this.color = color; }
    }
    private static void appendColored(SpannableStringBuilder out, String value, int color) {
        int start = out.length();
        out.append(value);
        if (out.length() > start) out.setSpan(new ChatOutlineTextView.ColorSpan(color), start, out.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    }
    private static Message parse(String source, int baseColor) {
        // Only valid SA-MP color tags are interpreted. HTML-like strings and invalid tags remain literal.
        SpannableStringBuilder out = new SpannableStringBuilder();
        Matcher m = COLOR.matcher(source);
        int pos = 0, color = baseColor, accent = baseColor;
        while (m.find()) {
            String segment = source.substring(pos, m.start());
            if (out.length() == 0 && !segment.isEmpty()) accent = color;
            appendColored(out, segment, color);
            color = 0xFF000000 | Integer.parseInt(m.group(1), 16);
            if (out.length() == 0) accent = color;
            pos = m.end();
        }
        appendColored(out, source.substring(pos), color);
        if (out.length() == 0) appendColored(out, " ", color);
        return new Message(out, accent);
    }

    public class ChatAdapter extends RecyclerView.Adapter<ChatAdapter.ViewHolder> {
        private final LayoutInflater inflater;
        private final List<Message> lines;
        private final boolean previewOnly;
        private final float previewPixels;
        ChatAdapter(Context context, List<Message> lines) { this(context, lines, 0f); }
        ChatAdapter(Context context, List<Message> lines, float previewPixels) {
            this.lines = lines; this.inflater = LayoutInflater.from(context);
            this.previewPixels = previewPixels; this.previewOnly = previewPixels > 0f;
        }
        @NotNull @Override public ViewHolder onCreateViewHolder(@NotNull ViewGroup parent, int viewType) {
            return new ViewHolder(inflater.inflate(R.layout.chatline, parent, false));
        }
        @Override public void onBindViewHolder(ViewHolder holder, int position) {
            Message message = lines.get(position);
            float px = previewOnly ? previewPixels : textPixels;
            holder.itemView.animate().cancel();
            holder.itemView.setAlpha(1f);
            holder.itemView.setTranslationY(0f);
            boolean outline = isOutlineStyle();
            int timeMode = timeMode();
            holder.text.setText(message.text);
            holder.text.setTypeface(chatTypeface());
            holder.text.setLineSpacing(0f, 1.16f);
            holder.text.setTextSize(TypedValue.COMPLEX_UNIT_PX, px);
            int pad = Math.max(1, Math.round(px * .25f));
            int py = Math.max(1, Math.round(px * .09f));
            holder.text.setPadding(pad, py, pad, py);
            holder.text.setMinHeight(Math.round(px * 1.25f));
            holder.text.setOutlineEnabled(outline);
            holder.text.setShadowLayer(outline ? Math.max(.7f,px*.055f) : Math.max(.6f,px*.045f), 0, Math.max(.6f,px*.045f), 0xCC000000);
            if (outline) {
                holder.itemView.setBackground(null);
                holder.accent.setVisibility(View.GONE);
            } else {
                int alpha = Math.round(112 * pref("chat.transparency", 10, 1, 10) / 10f);
                // The row is full-width, including the time column; the color stripe follows time.
                GradientDrawable background = new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,
                        new int[]{alpha << 24, 0x00000000});
                // LR-style rounded leading edge around the timestamp; the stripe
                // stays square and the right edge still fades out to transparency.
                float radius = Math.max(1f, px * .24f);
                background.setCornerRadii(new float[]{radius, radius, 0f, 0f, 0f, 0f, radius, radius});
                holder.itemView.setBackground(background);
                holder.accent.setVisibility(View.VISIBLE);
                ViewGroup.LayoutParams stripe = holder.accent.getLayoutParams();
                stripe.width = Math.max(2, Math.round(px * .25f));
                holder.accent.setLayoutParams(stripe);
                holder.accent.setBackgroundColor(message.color);
            }
            holder.time.setVisibility(timeMode == 0 ? View.GONE : View.VISIBLE);
            if (timeMode != 0) {
                String label = timeMode == 1 ? message.time.substring(0,5) : message.time;
                holder.time.setText(label);
                holder.time.setTypeface(alternateFont);
                holder.time.setTextSize(TypedValue.COMPLEX_UNIT_PX, px * .70f);
                holder.time.setPadding(pad, 0, pad, 0);
                holder.time.setShadowLayer(Math.max(.6f,px*.045f),0,Math.max(.6f,px*.045f),0xBB000000);
                // Fixed width per format aligns messages and wrapped lines into one text column.
                ViewGroup.LayoutParams timeParams = holder.time.getLayoutParams();
                timeParams.width = (int)Math.ceil(holder.time.getPaint().measureText(timeMode == 1 ? "00:00" : "00:00:00")) + 2*pad + 2;
                holder.time.setLayoutParams(timeParams);
            }
            RecyclerView.LayoutParams lp = (RecyclerView.LayoutParams) holder.itemView.getLayoutParams();
            lp.bottomMargin = Math.max(1, Math.round(px * .11f));
            holder.itemView.setLayoutParams(lp);
            if (!previewOnly && message.animate) {
                message.animate = false;
                holder.itemView.setAlpha(0f);
                holder.itemView.setTranslationY(px * .18f);
                holder.itemView.animate().alpha(1f).translationY(0f).setDuration(150).start();
            }
        }
        @Override public int getItemCount() { return lines.size(); }
        public List<?> getItems() { return lines; }
        public class ViewHolder extends RecyclerView.ViewHolder {
            final ChatOutlineTextView text;
            final TextView time;
            final View accent;
            ViewHolder(View view) {
                super(view);
                text = view.findViewById(R.id.chat_line_text);
                time = view.findViewById(R.id.lr_chat_time);
                accent = view.findViewById(R.id.lr_chat_accent);
                if (!previewOnly) view.setOnClickListener(v -> ChatClick());
            }
        }
        public void addItem(String source, int color) {
            boolean follow = !binding.chatRecycler.canScrollVertically(1) && binding.chatRecycler.getScrollState() == RecyclerView.SCROLL_STATE_IDLE;
            if (lines.size() >= MAX_MESSAGES) { lines.remove(0); notifyItemRemoved(0); }
            Message message = parse(source,color);
            message.animate = follow && isShow;
            lines.add(message);
            notifyItemInserted(lines.size()-1);
            if (follow) binding.chatRecycler.scrollToPosition(lines.size()-1);
        }
    }
}
