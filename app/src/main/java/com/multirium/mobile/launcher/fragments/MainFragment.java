package com.multirium.mobile.launcher.fragments;

import static android.content.ContentValues.TAG;
import static com.multirium.mobile.core.Samp.activity;

import android.animation.TimeInterpolator;
import android.annotation.SuppressLint;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.media.SoundPool;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.provider.Settings;
import android.text.TextUtils;
import android.util.Log;
import android.view.Choreographer;
import android.view.HapticFeedbackConstants;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.AccelerateDecelerateInterpolator;
import android.view.animation.Animation;
import android.view.animation.AnimationUtils;
import android.widget.EditText;
import android.widget.ImageButton;
import android.widget.ImageView;
import android.widget.ProgressBar;
import android.widget.TextView;
import android.widget.Toast;

import androidx.appcompat.content.res.AppCompatResources;
import androidx.constraintlayout.widget.ConstraintLayout;
import androidx.core.content.FileProvider;
import androidx.fragment.app.Fragment;

import com.multirium.mobile.R;
import com.multirium.mobile.common.EasyAnimation;
import com.multirium.mobile.common.eliviya_view.PercentRecyclerView;
import com.multirium.mobile.databinding.LauncherMainBinding;
import com.multirium.mobile.core.Samp;
import com.multirium.mobile.launcher.Config;
import com.multirium.mobile.launcher.CreateCharacterController;
import com.multirium.mobile.launcher.LrLauncherPanel;
import com.multirium.mobile.launcher.Utils;
import com.multirium.mobile.launcher.fragments.adapter.NewsAdapter;
import com.multirium.mobile.launcher.util.Lists;
import com.multirium.mobile.launcher.util.Util;
import com.multirium.mobile.launcher.web.NewsInfoResponse;

import org.ini4j.Wini;

import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Locale;
import java.util.Timer;
import java.util.TimerTask;

import kotlin.Unit;
import kotlin.jvm.internal.Intrinsics;

public class MainFragment extends Fragment {

    public ConstraintLayout mMainLayout;


    private CreateCharacterController createCharacterController;
    private LrLauncherPanel lrPanel;
    private boolean lrConfirmed;

    private ImageButton btnTg, btnVk, btnSupport;
    private ImageButton btnBalancePlus;
    private TextView tvVipTitle;

    private ConstraintLayout launcherMainCurrentServer;
    private TextView launcherMainCurrentServerNum;
    private TextView launcherMainCurrentServerName;
    private TextView launcherMainCurrentServerOnlineInfo;
    private ProgressBar launcherMainCurrentServerProgress;

    private TextView tvLoginBadge;
    private TextView tvLoginValue;
    private TextView tvCharacterNick;

    private TextView tvBalanceValue;

    private TextView tvOnlineCount;

    private TextView badgeX3;

    private ConstraintLayout launcherVipCard;
    private TextView tvVipDays;
    private TextView chipAdmin;

    private ConstraintLayout nickOverlay;
    private ConstraintLayout nickCard;
    private ImageView btnNickClose;
    private TextView btnNickSave;
    private TextView btnNickSendLogs;
    private TextView btnLogout;

    private EditText etNickFirst;
    private EditText etNickLast;

    private ImageView btnChangeCharacter;
    private ConstraintLayout slot1;
    private ConstraintLayout slot2;
    private ConstraintLayout slot3;
    private TextView slot1Nick;
    private TextView slot2Nick;
    private TextView slot3Nick;
    private ImageView slot1Bind;
    private ImageView slot2Bind;
    private ImageView slot3Bind;
    private ImageButton slot1Clear;
    private ImageButton slot2Clear;
    private ImageButton slot3Clear;

    private boolean slotsOpened = false;

    private ConstraintLayout deleteOverlay;
    private ConstraintLayout deleteCard;
    private TextView deleteTitle;
    private TextView deleteDesc;
    private View deleteCancel;
    private View deleteConfirm;
    private int pendingDeleteSlot = -1;

    private final Handler ui = new Handler(Looper.getMainLooper());

    private SoundPool soundPool;
    private int clickSoundId = 0;
    private volatile boolean clickSoundLoaded = false;

    private static final String PREFS_LAUNCHER = "launcher_prefs";
    private static final String KEY_SELECTED_SLOT = "selected_slot";
    private static final String KEY_NICK_1 = "nick_1";
    private static final String KEY_NICK_2 = "nick_2";
    private static final String KEY_NICK_3 = "nick_3";
    private static final String KEY_SKIN_1 = "skin_1";
    private static final String KEY_SKIN_2 = "skin_2";
    private static final String KEY_SKIN_3 = "skin_3";

    private static final String KEY_BIND_1 = "bind_1";
    private static final String KEY_BIND_2 = "bind_2";
    private static final String KEY_BIND_3 = "bind_3";
    private static final String KEY_BIND_CHECKING_1 = "bind_check_1";
    private static final String KEY_BIND_CHECKING_2 = "bind_check_2";
    private static final String KEY_BIND_CHECKING_3 = "bind_check_3";

    private static final String DEFAULT_NICK = "Nick_Name";
    private static final int DEFAULT_SKIN = 94;

    private SharedPreferences launcherPrefs;
    private int selectedSlot = 1;

    public LauncherMainBinding _binding;
    NewsAdapter newsAdapter;
    ArrayList<NewsInfoResponse> nlist;

    public final LauncherMainBinding getBinding() {
        LauncherMainBinding launcherMainBinding = this._binding;
        Intrinsics.checkNotNull(launcherMainBinding);
        return launcherMainBinding;
    }

    public void onCreate(Bundle bundle) {
        super.onCreate(bundle);
    }

    public View onCreateView(LayoutInflater layoutInflater, ViewGroup viewGroup, Bundle bundle) {
        Intrinsics.checkNotNullParameter(layoutInflater, "inflater");
        this._binding = LauncherMainBinding.inflate(layoutInflater, viewGroup, false);
        ConstraintLayout root = getBinding().getRoot();
        Intrinsics.checkNotNullExpressionValue(root, "getRoot(...)");
        return root;
    }

    @Override
    public void onViewCreated(View view, Bundle bundle) {
        Intrinsics.checkNotNullParameter(view, "view");
        super.onViewCreated(view, bundle);

        Utils.prepareClientSettings(requireContext());
        initLauncherUI();
        initCreateCharacterController();
        LoadNick();

        Animation fadeIn = AnimationUtils.loadAnimation(requireContext(), R.anim.fade_in);
        Animation fadeOut = AnimationUtils.loadAnimation(requireContext(), R.anim.fade_out);
        Animation buttonClick = AnimationUtils.loadAnimation(requireContext(), R.anim.button_click);

        getBinding().accountControlScreen.startAnimation(fadeIn);
        getBinding().accountControlScreen.setVisibility(View.VISIBLE);

        try {
            Wini w = new Wini(new File(Config.GAME_PATH + "/SAMP/settings.ini"));
            String name = w.get("client", "name");
            w.store();
        } catch (IOException e) {
            e.printStackTrace();
        }

        getBinding().launcherMainPlayBtn.setOnClickListener(v -> {
            getBinding().loader.setVisibility(View.VISIBLE);
            getBinding().loader.startAnimation(fadeIn);
            startGameTimer();
        });

        getBinding().launcherMainCurrentServer.setOnClickListener(v -> {
            openServerSelectionFragment();
        });

        PercentRecyclerView percentRecyclerView2 = getBinding().launcherMainNewsRc;
        this.nlist = Lists.nlist;
        newsAdapter = new NewsAdapter(getContext(), nlist);
        percentRecyclerView2.setAdapter(newsAdapter);
        updateServerUI();

        getBinding().accountControlScreen.setVisibility(View.GONE);
        installLrPanel();
        requireActivity().getOnBackPressedDispatcher().addCallback(getViewLifecycleOwner(), new androidx.activity.OnBackPressedCallback(true) {
            @Override public void handleOnBackPressed() {
                if(createCharacterController!=null && createCharacterController.handleBack())return;
                if(deleteOverlay!=null&&deleteOverlay.getVisibility()==View.VISIBLE){dismissSlotDeleteOverlay(null);return;}
                if(lrPanel!=null&&lrPanel.back())return;
                setEnabled(false);requireActivity().getOnBackPressedDispatcher().onBackPressed();setEnabled(true);
            }
        });
    }

    private void installLrPanel() {
        lrPanel = new LrLauncherPanel(requireActivity(), new LrLauncherPanel.Host() {
            public int selected(){return selectedSlot;}
            public String nick(int slot){return getSlotNick(slot);}
            public boolean empty(int slot){return isSlotEmpty(slot);}
            public String serverName(){return requireActivity().getSharedPreferences("server_prefs",Context.MODE_PRIVATE).getString("serverName","EUROPA MOBILE #1");}
            public void select(int slot){selectSlot(slot,false);}
            public void clear(int slot){onClearSlotPressed(slot);}
            public void logout(){clearSlot(selectedSlot);resetClientNickToDefault();}
            public void proceed(){
                if(isSlotEmpty(selectedSlot)){createCharacterController.show(selectedSlot);return;}
                syncNickToClientAndIni(getSlotNick(selectedSlot));lrConfirmed=true;lrPanel.setBusy(true);startGameTimer();
            }
            public void server(){openServerSelectionFragment();}
            public void social(String name){
                String url="tg".equals(name)?"https://t.me/berg_russia":"vk".equals(name)?"https://vk.com/berg_russia":null;
                if(url==null){toast("Ссылка сообщества не настроена");return;}
                try{startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse(url)));}catch(Exception e){toast("Не удалось открыть ссылку");}
            }
            public void click(View v){playClickSound();hapticTick(v);}
        });
        mMainLayout.addView(lrPanel,new ConstraintLayout.LayoutParams(-1,-1));
    }

    private void initCreateCharacterController() {
        CreateCharacterController.Host host = new CreateCharacterController.Host() {
            @Override
            public void playClickSound() {
                MainFragment.this.playClickSound();
            }

            @Override
            public void buttonClick(View v) {
                MainFragment.this.buttonClick(v);
            }

            @Override
            public void hapticTick(View v) {
                MainFragment.this.hapticTick(v);
            }

            @Override
            public void forcedAnim(long durationMs, CreateCharacterController.FloatUpdate update, CreateCharacterController.EndCb end) {
                MainFragment.this.forcedAnim(durationMs,
                        new FloatUpdate() {
                            @Override
                            public void update(float f) {
                                if (update != null) update.update(f);
                            }
                        },
                        new EndCb() {
                            @Override
                            public void end() {
                                if (end != null) end.end();
                            }
                        }
                );
            }

            @Override
            public void setLauncherSkin(int skinId) {
                MainFragment.this.setLauncherSkin(skinId);
            }

            @Override
            public boolean isSlotEmpty(int slot) {
                return MainFragment.this.isSlotEmpty(slot);
            }

            @Override
            public String getSlotNick(int slot) {
                return MainFragment.this.getSlotNick(slot);
            }

            @Override
            public void setSlotNick(int slot, String nick) {
                MainFragment.this.setSlotNick(slot, nick);
            }

            @Override
            public int getSlotSkin(int slot) {
                return MainFragment.this.getSlotSkin(slot);
            }

            @Override
            public void setSlotSkin(int slot, int skinId) {
                MainFragment.this.setSlotSkin(slot, skinId);
            }

            @Override
            public void setBindStatus(int slot, boolean bound) {
                MainFragment.this.setBindStatus(slot, bound);
            }

            @Override
            public void ensureUniqueNicks() {
                MainFragment.this.ensureUniqueNicks();
            }

            @Override
            public void updateSlotsListUI() {
                MainFragment.this.updateSlotsListUI();
            }

            @Override
            public void applySelectedSlotToUIAndClient(boolean fromUser) {
                MainFragment.this.applySelectedSlotToUIAndClient(fromUser);
            }

            @Override
            public void requestCreateCharacter(int slot, String nick, int skin, int sex, CreateCharacterController.CreateCb cb) {
                setSlotNick(slot, nick);
                setSlotSkin(slot, skin);
                setBindStatus(slot, false);
                setBindChecking(slot, false);
                ensureUniqueNicks();
                syncNickToClientAndIni(nick);
                updateSlotsListUI();
                applySelectedSlotToUIAndClient(false);
                toast("Персонаж создан: " + nick);
                if (cb != null) cb.onSuccess(nick, skin);
            }

            @Override
            public void checkNickExists(String nick, CreateCharacterController.NickCheckCb cb) {
                if (cb != null) cb.onResult(false);
            }

            @Override
            public void toast(String text) {
                MainFragment.this.toast(text);
            }

            @Override
            public void hideSystemUI() {
                MainFragment.this.hideSystemUI();
            }
        };

        createCharacterController = new CreateCharacterController(requireActivity(), mMainLayout, host);
    }

    private void bindViews() {
        mMainLayout = getBinding().getRoot();

        btnTg = mMainLayout.findViewById(R.id.btnTg);
        btnVk = mMainLayout.findViewById(R.id.btnVk);
        btnSupport = mMainLayout.findViewById(R.id.btnSupport);


        btnLogout = mMainLayout.findViewById(R.id.btnLogout);

        launcherMainCurrentServer = mMainLayout.findViewById(R.id.launcherMainCurrentServer);
        launcherMainCurrentServerNum = mMainLayout.findViewById(R.id.launcherMainCurrentServerNum);
        launcherMainCurrentServerName = mMainLayout.findViewById(R.id.launcherMainCurrentServerName);
        launcherMainCurrentServerOnlineInfo = mMainLayout.findViewById(R.id.launcher_main_current_server_online_info);
        launcherMainCurrentServerProgress = mMainLayout.findViewById(R.id.launcherMainCurrentServerProgress);

        tvLoginBadge = mMainLayout.findViewById(R.id.tvLoginBadge);
        tvLoginValue = mMainLayout.findViewById(R.id.tvLoginValue);
        tvCharacterNick = mMainLayout.findViewById(R.id.tvCharacterNick);

        nickOverlay = mMainLayout.findViewById(R.id.nickOverlay);
        nickCard = mMainLayout.findViewById(R.id.nickCard);

        btnNickClose = mMainLayout.findViewById(R.id.btnNickClose);
        btnNickSave = mMainLayout.findViewById(R.id.btnNickSave);
        btnNickSendLogs = mMainLayout.findViewById(R.id.btnNickSendLogs);

        etNickFirst = mMainLayout.findViewById(R.id.etNickFirst);
        etNickLast = mMainLayout.findViewById(R.id.etNickLast);

        btnChangeCharacter = mMainLayout.findViewById(R.id.btnChangeCharacter);

        slot1 = mMainLayout.findViewById(R.id.slot1);
        slot2 = mMainLayout.findViewById(R.id.slot2);
        slot3 = mMainLayout.findViewById(R.id.slot3);

        slot1Clear = mMainLayout.findViewById(R.id.slot1Clear);
        slot2Clear = mMainLayout.findViewById(R.id.slot2Clear);
        slot3Clear = mMainLayout.findViewById(R.id.slot3Clear);

        slot1Nick = mMainLayout.findViewById(R.id.slot1Nick);
        slot2Nick = mMainLayout.findViewById(R.id.slot2Nick);
        slot3Nick = mMainLayout.findViewById(R.id.slot3Nick);

        slot1Bind = mMainLayout.findViewById(R.id.slot1Bind);
        slot2Bind = mMainLayout.findViewById(R.id.slot2Bind);
        slot3Bind = mMainLayout.findViewById(R.id.slot3Bind);


        if (btnChangeCharacter != null) {
            Log.d("MainFragment", "btnChangeCharacter найден!");
        } else {
            Log.e("MainFragment", "btnChangeCharacter НЕ НАЙДЕН!");
        }
    }

    private void initLauncherUI() {
        launcherPrefs = requireActivity().getSharedPreferences(PREFS_LAUNCHER, Context.MODE_PRIVATE);

        bindViews();

        String iniNick = safeNick(readNickFromIni());
        if (!TextUtils.isEmpty(iniNick)) {
            String s1 = getSlotNick(1);
            if (TextUtils.isEmpty(s1) || DEFAULT_NICK.equalsIgnoreCase(s1)) {
                setSlotNick(1, iniNick);
            }
        }

        ensureDefaults();

        selectedSlot = clampSlot(launcherPrefs.getInt(KEY_SELECTED_SLOT, 1));
        if (isSlotEmpty(selectedSlot)) {
            for (int i = 1; i <= 3; i++) {
                if (!isSlotEmpty(i)) {
                    selectedSlot = i;
                    break;
                }
            }
        }
        launcherPrefs.edit().putInt(KEY_SELECTED_SLOT, selectedSlot).apply();

        updateServerUI();
        hideNickOverlayInstant();
        forceHideSlotsInstant();
        applySelectedSlotToUIAndClient(false);
        forceCheckBindForSlot(selectedSlot, "init");

        View.OnClickListener click = v -> {
            playClickSound();
            buttonClick(v);
            hapticTick(v);
        };

        if (btnChangeCharacter != null) {
            btnChangeCharacter.setOnClickListener(v -> {
                click.onClick(v);
                toggleSlots();
                Log.d("MainFragment", "btnChangeCharacter нажата!");
            });
        }

        if (btnLogout != null) btnLogout.setOnClickListener(v -> {
            click.onClick(v);
            logoutSelectedSlotFancy();
        });

        if (launcherMainCurrentServer != null) launcherMainCurrentServer.setOnClickListener(v -> {
            click.onClick(v);
            openServerSelection();
        });

        if (tvLoginBadge != null) tvLoginBadge.setOnClickListener(v -> {
            click.onClick(v);
            if (!isSlotEmpty(selectedSlot)) {
                toast("Слот уже занят — смена ника отключена");
                return;
            }
            prefillNickInputsFromSelectedSlot();
            showNickOverlay();
        });

        if (btnNickClose != null) btnNickClose.setOnClickListener(v -> { click.onClick(v); hideNickOverlay(); });
        if (btnNickSave != null) btnNickSave.setOnClickListener(v -> { click.onClick(v); saveNickToSelectedSlot(); });
        if (btnNickSendLogs != null) btnNickSendLogs.setOnClickListener(v -> { click.onClick(v); sendLogFile(); });

        if (slot1 != null) slot1.setOnClickListener(v -> { click.onClick(v); selectSlot(1, true); });
        if (slot2 != null) slot2.setOnClickListener(v -> { click.onClick(v); selectSlot(2, true); });
        if (slot3 != null) slot3.setOnClickListener(v -> { click.onClick(v); selectSlot(3, true); });

        if (slot1Clear != null) slot1Clear.setOnClickListener(v -> { click.onClick(v); onClearSlotPressed(1); });
        if (slot2Clear != null) slot2Clear.setOnClickListener(v -> { click.onClick(v); onClearSlotPressed(2); });
        if (slot3Clear != null) slot3Clear.setOnClickListener(v -> { click.onClick(v); onClearSlotPressed(3); });

        updateSlotsListUI();
    }

    private void toggleSlots() {
        slotsOpened = !slotsOpened;
        Log.d("MainFragment", "toggleSlots: " + slotsOpened);
        if (slotsOpened) {
            showSlotsAnimated();
        } else {
            hideSlotsAnimated();
        }
    }

    private void showSlotsAnimated() {
        if (slot1 != null) {
            slot1.setVisibility(View.VISIBLE);
            slot1.setAlpha(1f);
        }
        if (slot2 != null) {
            slot2.setVisibility(View.VISIBLE);
            slot2.setAlpha(1f);
        }
        if (slot3 != null) {
            slot3.setVisibility(View.VISIBLE);
            slot3.setAlpha(1f);
        }
    }

    private void hideSlotsAnimated() {
        if (slot1 != null) slot1.setVisibility(View.GONE);
        if (slot2 != null) slot2.setVisibility(View.GONE);
        if (slot3 != null) slot3.setVisibility(View.GONE);
    }

    private void forceHideSlotsInstant() {
        if (slot1 != null) { slot1.setAlpha(1f); slot1.setTranslationY(0f); slot1.setVisibility(View.GONE); }
        if (slot2 != null) { slot2.setAlpha(1f); slot2.setTranslationY(0f); slot2.setVisibility(View.GONE); }
        if (slot3 != null) { slot3.setAlpha(1f); slot3.setTranslationY(0f); slot3.setVisibility(View.GONE); }
    }

    public final void sendLogFile() {
        File file = new File(requireContext().getApplicationContext().getExternalFilesDir((String) null), "samp_log.txt");
        if (!file.exists() || file.length() == 0) file = new File(requireContext().getExternalFilesDir(null), "boot_log.txt");
        if (file.exists()) {
            Context requireContext = requireContext();
            Uri uriForFile = FileProvider.getUriForFile(requireContext, requireContext().getApplicationContext().getPackageName() + ".provider", file);
            Intent intent = new Intent("android.intent.action.SEND");
            intent.setType("text/plain");
            intent.putExtra("android.intent.extra.STREAM", uriForFile);
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            startActivity(Intent.createChooser(intent, "Отправить логи"));
            return;
        }
        Toast.makeText(requireContext(), "Файл samp_log.txt не найден", Toast.LENGTH_SHORT).show();
    }

    private void toast(String text) {
        Toast.makeText(getContext(), text, Toast.LENGTH_SHORT).show();
    }

    @SuppressLint("SetTextI18n")
    public final void updateServerUI() {
        SharedPreferences prefs = requireActivity().getSharedPreferences("server_prefs", Context.MODE_PRIVATE);
        int serverId = prefs.getInt("serverId", 1);
        String serverName = prefs.getString("serverName", "EUROPA MOBILE #1");
        int onlinePlayers = prefs.getInt("onlinePlayers", 0);
        int maxPlayers = prefs.getInt("maxPlayers", 1000);
        boolean isAvailable = prefs.getBoolean("isAvailable", true);
        setServerNumberStyle(serverId);
        getBinding().launcherMainCurrentServerProgress.setProgress(calculatePlayerProgress(onlinePlayers, maxPlayers));
        if (onlinePlayers > 600) {
            getBinding().launcherMainCurrentServerProgress.setProgressDrawable(
                    AppCompatResources.getDrawable(getBinding().getRoot().getContext(), R.drawable.launcher_server_online_high_progress_bar));
        } else if (onlinePlayers < 300 || onlinePlayers >= 601) {
            getBinding().launcherMainCurrentServerProgress.setProgressDrawable(
                    AppCompatResources.getDrawable(getBinding().getRoot().getContext(), R.drawable.launcher_server_online_low_progress_bar));
        } else {
            getBinding().launcherMainCurrentServerProgress.setProgressDrawable(
                    AppCompatResources.getDrawable(getBinding().getRoot().getContext(), R.drawable.launcher_server_online_medium_progress_bar));
        }
        if (!isAvailable) {
            getBinding().launcherMainCurrentServerProgress.setVisibility(View.GONE);
            getBinding().launcherMainCurrentServerOnlineInfo.setText("СЕРВЕР ВЫКЛЮЧЕН");
            getBinding().launcherMainCurrentServerOnlineInfo.setVisibility(View.VISIBLE);
        } else {
            getBinding().launcherMainCurrentServerProgress.setVisibility(View.VISIBLE);
            getBinding().launcherMainCurrentServerOnlineInfo.setText("ОНЛАЙН СЕРВЕРА: " + onlinePlayers + " из " + maxPlayers);
            getBinding().launcherMainCurrentServerOnlineInfo.setVisibility(View.VISIBLE);
        }
        getBinding().launcherMainCurrentServerName.setText(serverName);
    }

    private int calculatePlayerProgress(int onlinePlayers, int maxPlayers) {
        if (maxPlayers > 0) {
            return (int) ((((double) onlinePlayers) / ((double) maxPlayers)) * 100);
        }
        return 0;
    }

    private void openUrl(String url) {
        try { activity.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url))); }
        catch (Throwable ignored) {}
    }

    private void ensureDefaults() {
        if (!launcherPrefs.contains(KEY_NICK_1)) launcherPrefs.edit().putString(KEY_NICK_1, DEFAULT_NICK).apply();
        if (!launcherPrefs.contains(KEY_NICK_2)) launcherPrefs.edit().putString(KEY_NICK_2, DEFAULT_NICK).apply();
        if (!launcherPrefs.contains(KEY_NICK_3)) launcherPrefs.edit().putString(KEY_NICK_3, DEFAULT_NICK).apply();

        if (!launcherPrefs.contains(KEY_SKIN_1)) launcherPrefs.edit().putInt(KEY_SKIN_1, DEFAULT_SKIN).apply();
        if (!launcherPrefs.contains(KEY_SKIN_2)) launcherPrefs.edit().putInt(KEY_SKIN_2, DEFAULT_SKIN).apply();
        if (!launcherPrefs.contains(KEY_SKIN_3)) launcherPrefs.edit().putInt(KEY_SKIN_3, DEFAULT_SKIN).apply();

        if (!launcherPrefs.contains(KEY_BIND_1)) launcherPrefs.edit().putBoolean(KEY_BIND_1, false).apply();
        if (!launcherPrefs.contains(KEY_BIND_2)) launcherPrefs.edit().putBoolean(KEY_BIND_2, false).apply();
        if (!launcherPrefs.contains(KEY_BIND_3)) launcherPrefs.edit().putBoolean(KEY_BIND_3, false).apply();
        if (!launcherPrefs.contains(KEY_BIND_CHECKING_1)) launcherPrefs.edit().putBoolean(KEY_BIND_CHECKING_1, false).apply();
        if (!launcherPrefs.contains(KEY_BIND_CHECKING_2)) launcherPrefs.edit().putBoolean(KEY_BIND_CHECKING_2, false).apply();
        if (!launcherPrefs.contains(KEY_BIND_CHECKING_3)) launcherPrefs.edit().putBoolean(KEY_BIND_CHECKING_3, false).apply();

        String n1 = safeNick(getSlotNick(1));
        String n2 = safeNick(getSlotNick(2));
        String n3 = safeNick(getSlotNick(3));
        if (!TextUtils.isEmpty(n1) && !DEFAULT_NICK.equalsIgnoreCase(n1)) {
            if (n1.equalsIgnoreCase(n2)) setSlotNick(2, DEFAULT_NICK);
            if (n1.equalsIgnoreCase(n3)) setSlotNick(3, DEFAULT_NICK);
        }
        if (!TextUtils.isEmpty(n2) && !DEFAULT_NICK.equalsIgnoreCase(n2)) {
            if (n2.equalsIgnoreCase(n3)) setSlotNick(3, DEFAULT_NICK);
        }
    }

    private String safeNick(String s) { return s == null ? "" : s.trim(); }

    private void setSlotNick(int slot, String nick) {
        slot = clampSlot(slot);
        String v = safeNick(nick);
        if (TextUtils.isEmpty(v)) v = DEFAULT_NICK;

        SharedPreferences.Editor ed = launcherPrefs.edit();
        if (slot == 1) ed.putString(KEY_NICK_1, v);
        else if (slot == 2) ed.putString(KEY_NICK_2, v);
        else ed.putString(KEY_NICK_3, v);
        ed.apply();
    }

    private String getSlotNick(int slot) {
        slot = clampSlot(slot);
        if (slot == 1) return launcherPrefs.getString(KEY_NICK_1, DEFAULT_NICK);
        if (slot == 2) return launcherPrefs.getString(KEY_NICK_2, DEFAULT_NICK);
        return launcherPrefs.getString(KEY_NICK_3, DEFAULT_NICK);
    }

    private int getSlotSkin(int slot) {
        slot = clampSlot(slot);
        if (slot == 1) return launcherPrefs.getInt(KEY_SKIN_1, DEFAULT_SKIN);
        if (slot == 2) return launcherPrefs.getInt(KEY_SKIN_2, DEFAULT_SKIN);
        return launcherPrefs.getInt(KEY_SKIN_3, DEFAULT_SKIN);
    }

    private void setSlotSkin(int slot, int skinId) {
        slot = clampSlot(slot);
        int s = Math.max(0, Math.min(311, skinId));

        SharedPreferences.Editor ed = launcherPrefs.edit();
        if (slot == 1) ed.putInt(KEY_SKIN_1, s);
        else if (slot == 2) ed.putInt(KEY_SKIN_2, s);
        else ed.putInt(KEY_SKIN_3, s);
        ed.apply();
    }

    private int clampSlot(int slot) { return Math.max(1, Math.min(3, slot)); }

    private String readNickFromIni() {
        try {
            File settingsFile = getSettingsIniFile();
            if (settingsFile == null || !settingsFile.exists()) return null;

            Wini w = new Wini(settingsFile);
            return w.get("client", "name");
        } catch (Throwable t) {
            return null;
        }
    }

    private File getSettingsIniFile() {
        File base = requireActivity().getExternalFilesDir(null);
        if (base == null) return null;

        File sampDir = new File(base, "SAMP");
        if (!sampDir.exists()) sampDir.mkdirs();

        return new File(sampDir, "settings.ini");
    }

    private boolean isSlotEmpty(int slot) {
        String n = getSlotNick(slot);
        return TextUtils.isEmpty(n) || DEFAULT_NICK.equalsIgnoreCase(n);
    }

    private void resetClientNickToDefault() {
        try { writeNickToIniCompat(DEFAULT_NICK); } catch (Throwable ignored) {}
    }

    private void logoutSelectedSlotFancy() {
        final int slot = selectedSlot;

        if (nickCard != null) {
            forcedAnim(140, f -> {
                float inv = 1f - f;
                nickCard.setScaleX(1f - 0.02f * f);
                nickCard.setScaleY(1f - 0.02f * f);
                nickCard.setAlpha(inv);
            }, () -> {
                clearSlot(slot);
                resetClientNickToDefault();

                int newSel = slot;
                if (isSlotEmpty(newSel)) {
                    for (int i = 1; i <= 3; i++) {
                        if (!isSlotEmpty(i)) { newSel = i; break; }
                    }
                }
                selectedSlot = clampSlot(newSel);
                launcherPrefs.edit().putInt(KEY_SELECTED_SLOT, selectedSlot).apply();

                applySelectedSlotToUIAndClient(false);
                updateSlotsListUI();

                hideNickOverlayInstant();

                if (isSlotEmpty(selectedSlot)) {
                    prefillNickInputsFromSelectedSlot();
                    showNickOverlay();
                }

                if (nickCard != null) {
                    nickCard.setScaleX(1f);
                    nickCard.setScaleY(1f);
                    nickCard.setAlpha(1f);
                }

                toast("Слот очищен");
            });
        } else {
            clearSlot(slot);
            applySelectedSlotToUIAndClient(false);
            updateSlotsListUI();
            hideNickOverlay();
            toast("Слот очищен");
        }
    }

    private void openServerSelection() { toast("Заглушка: экран выбора сервера"); }

    private String getDeviceIdSafe() {
        String androidId = "";
        try { androidId = Settings.Secure.getString(requireActivity().getContentResolver(), Settings.Secure.ANDROID_ID); }
        catch (Exception ignored) {}
        if (TextUtils.isEmpty(androidId)) androidId = "unknown";
        return androidId;
    }

    private boolean nickPartOk(String s) {
        if (s == null) return false;
        String t = safe(s);
        if (t.length() < 3) return false;
        if (t.length() > 12) return false;

        for (int i = 0; i < t.length(); i++) {
            char c = t.charAt(i);
            boolean ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
            if (!ok) return false;
        }
        return true;
    }

    private String safe(String s) { return s == null ? "" : s.trim(); }

    private void saveNickToSelectedSlot() {
        if (!isSlotEmpty(selectedSlot)) {
            toast("Слот уже занят — смена ника отключена");
            hideNickOverlay();
            return;
        }

        String first = etNickFirst != null ? etNickFirst.getText().toString().trim() : "";
        String last  = etNickLast  != null ? etNickLast.getText().toString().trim()  : "";

        if (!nickPartOk(first)) { toast("Имя: латиница/цифры, минимум 3 символа"); return; }
        if (!nickPartOk(last))  { toast("Фамилия: латиница/цифры, минимум 3 символа"); return; }

        final String nick = first + "_" + last;

        for (int i = 1; i <= 3; i++) {
            if (i == selectedSlot) continue;
            if (nick.equalsIgnoreCase(getSlotNick(i))) {
                toast("Этот ник уже используется в другом слоте");
                return;
            }
        }

        setSlotNick(selectedSlot, nick);
        syncNickToClientAndIni(nick);

        if (tvLoginValue != null) tvLoginValue.setText(nick);
        if (tvCharacterNick != null) tvCharacterNick.setText(nick.toUpperCase(Locale.ROOT));

        setBindChecking(selectedSlot, true);
        updateSlotsListUI();
        hideNickOverlay();
        toast("Ник сохранён");
    }

    private void animIn(View v, long delay) {
        if (v == null) return;
        v.setAlpha(0f);
        v.setTranslationY(18f);
        Runnable run = () -> forcedAnim(180, f -> {
            v.setAlpha(f);
            v.setTranslationY(18f * (1f - f));
        }, null);
        if (delay > 0) v.postDelayed(run, delay);
        else run.run();
    }

    private void animOut(View v, long delay, EndCb end) {
        if (v == null) {
            if (end != null) end.end();
            return;
        }
        final float a0 = v.getAlpha();
        final float y0 = v.getTranslationY();
        Runnable run = () -> forcedAnim(180, f -> {
            v.setAlpha(a0 * (1f - f));
            v.setTranslationY(y0 + 18f * f);
        }, end);
        if (delay > 0) v.postDelayed(run, delay);
        else run.run();
    }

    private void logBind(String msg) { Log.i(TAG, msg); }

    private void forceCheckBindForSlot(int slot, String reason) {
        final int s = clampSlot(slot);
        final String desired = safeNick(getSlotNick(s));

        if (!isRealNick(desired)) {
            logBind("forceCheckBind: slot=" + s + " reason=" + reason + " => empty");
            setBindChecking(s, false);
            setBindStatus(s, false);
            updateSlotsListUI();
            return;
        }
    }

    private void selectSlot(int slot, boolean closeDropdown) {
        slot = clampSlot(slot);
        selectedSlot = slot;
        launcherPrefs.edit().putInt(KEY_SELECTED_SLOT, selectedSlot).apply();

        applySelectedSlotToUIAndClient(true);
        forceCheckBindForSlot(selectedSlot, "slot_switch");
        updateSlotsListUI();

        if (closeDropdown && slotsOpened) {
            slotsOpened = false;
            hideSlotsAnimated();
        }
    }

    private void onClearSlotPressed(int slot) {
        final String nick = getSlotNick(slot);

        if (!isRealNick(nick)) {
            toast("Слот №" + slot + " уже пуст");
            return;
        }

        final int finalSlot = slot;
        showSlotDeleteOverlay(finalSlot, nick);
    }

    private void setBindChecking(int slot, boolean checking) {
        launcherPrefs.edit().putBoolean(bindCheckingKey(slot), checking).apply();
    }

    private void setBindStatus(int slot, boolean bound) {
        launcherPrefs.edit().putBoolean(bindKey(slot), bound).apply();
    }

    private void ensureUniqueNicks() {
        String n1 = safeNick(getSlotNick(1));
        String n2 = safeNick(getSlotNick(2));
        String n3 = safeNick(getSlotNick(3));

        if (!isRealNick(n1)) n1 = "";
        if (!isRealNick(n2)) n2 = "";
        if (!isRealNick(n3)) n3 = "";

        if (!TextUtils.isEmpty(n1)) {
            if (n1.equalsIgnoreCase(n2)) setSlotNick(2, DEFAULT_NICK);
            if (n1.equalsIgnoreCase(n3)) setSlotNick(3, DEFAULT_NICK);
        }
        if (!TextUtils.isEmpty(n2)) {
            if (n2.equalsIgnoreCase(n3)) setSlotNick(3, DEFAULT_NICK);
        }
    }

    private void clearSlot(int slot) {
        slot = clampSlot(slot);

        setSlotNick(slot, DEFAULT_NICK);
        setSlotSkin(slot, DEFAULT_SKIN);
        setBindChecking(slot, false);
        setBindStatus(slot, false);

        ensureUniqueNicks();

        if (selectedSlot == slot) {
            applySelectedSlotToUIAndClient(true);
        }

        updateSlotsListUI();
        toast("Слот №" + slot + " очищен");
    }

    private void syncNickToClientAndIniAllowDefault(String nick) {
        String n = safeNick(nick);
        if (TextUtils.isEmpty(n)) n = DEFAULT_NICK;

        try {
            writeNickToIniCompat(n);
        } catch (Throwable ignored) {}
    }

    @SuppressLint("SetTextI18n")
    private void applySelectedSlotToUIAndClient(boolean fromUser) {
        final String desiredNick = safeNick(getSlotNick(selectedSlot));

        if (tvLoginValue != null) tvLoginValue.setText(desiredNick);
        if (tvCharacterNick != null) tvCharacterNick.setText(desiredNick.toUpperCase(Locale.ROOT));

        syncNickToClientAndIniAllowDefault(desiredNick);

        final String actualNick = getClientNickSafe(desiredNick);

        if (isRealNick(actualNick) && !actualNick.equalsIgnoreCase(desiredNick)) {
            setSlotNick(selectedSlot, actualNick);
            ensureUniqueNicks();
            if (tvLoginValue != null) tvLoginValue.setText(actualNick);
            if (tvCharacterNick != null) tvCharacterNick.setText(actualNick.toUpperCase(Locale.ROOT));
            syncNickToClientAndIni(actualNick);
        }

        if (fromUser && !isRealNick(actualNick)) {
            if (createCharacterController != null) {
                createCharacterController.show(selectedSlot);
            } else {
                toast("Слот пустой — создайте персонажа");
                prefillNickInputsFromSelectedSlot();
                showNickOverlay();
            }
        }
    }

    private String getClientNickSafe(String fallbackNick) {
        return safeNick(fallbackNick);
    }

    private void syncNickToClientAndIni(String nick) {
        String n = safeNick(nick);
        if (!isRealNick(n)) return;

        try {
            writeNickToIniCompat(n);
        } catch (Throwable ignored) {}
    }

    private void writeNickToIniCompat(String nick) throws Exception {
        File f = getSettingsIniFile();
        if (f == null) return;
        if (!f.exists()) f.createNewFile();

        Wini w = new Wini(f);
        if (w.get("client") == null) w.add("client");
        w.put("client", "name", nick);
        w.store();
    }

    private void showNickOverlay() {
        if (nickOverlay == null) return;

        nickOverlay.setVisibility(View.VISIBLE);
        nickOverlay.setAlpha(0f);

        if (nickCard != null) {
            nickCard.setAlpha(0f);
            nickCard.setScaleX(0.96f);
            nickCard.setScaleY(0.96f);
            nickCard.setTranslationY(24f);
        }

        forcedAnim(220, f -> {
            nickOverlay.setAlpha(f);
            if (nickCard != null) {
                nickCard.setAlpha(f);
                nickCard.setScaleX(0.96f + 0.04f * f);
                nickCard.setScaleY(0.96f + 0.04f * f);
                nickCard.setTranslationY(24f * (1f - f));
            }
        }, null);
    }

    private void prefillNickInputsFromSelectedSlot() {
        String name = safeNick(getSlotNick(selectedSlot));
        if (DEFAULT_NICK.equalsIgnoreCase(name)) name = "";

        String first = "";
        String last = "";
        if (name.contains("_")) {
            String[] parts = name.split("_", 2);
            if (parts.length == 2) { first = parts[0]; last = parts[1]; }
        }

        if (etNickFirst != null) etNickFirst.setText(first);
        if (etNickLast != null) etNickLast.setText(last);
    }

    private void ensureSlotDeleteOverlay() {
        if (deleteOverlay != null) return;
        if (requireActivity() == null || mMainLayout == null) return;

        try {
            ViewGroup root = (ViewGroup) mMainLayout;

            deleteOverlay = (ConstraintLayout) requireActivity().getLayoutInflater().inflate(R.layout.overlay_slot_delete_confirm, root, false);
            deleteOverlay.setVisibility(View.GONE);
            deleteOverlay.setAlpha(0f);

            deleteCard = deleteOverlay.findViewById(R.id.deleteCard);
            deleteTitle = deleteOverlay.findViewById(R.id.deleteTitle);
            deleteDesc = deleteOverlay.findViewById(R.id.deleteDesc);
            deleteCancel = deleteOverlay.findViewById(R.id.deleteCancel);
            deleteConfirm = deleteOverlay.findViewById(R.id.deleteConfirm);

            deleteOverlay.setOnClickListener(v -> dismissSlotDeleteOverlay(null));
            if (deleteCard != null) deleteCard.setOnClickListener(v -> { });

            if (deleteCancel != null) {
                deleteCancel.setOnClickListener(v -> {
                    playClickSound();
                    buttonClick(v);
                    hapticTick(v);
                    pendingDeleteSlot = -1;
                    dismissSlotDeleteOverlay(null);
                });
            }

            if (deleteConfirm != null) {
                deleteConfirm.setOnClickListener(v -> {
                    playClickSound();
                    buttonClick(v);
                    hapticTick(v);
                    final int s = pendingDeleteSlot;
                    pendingDeleteSlot = -1;
                    dismissSlotDeleteOverlay(() -> {
                        if (s > 0) clearSlot(s);
                    });
                });
            }

            root.addView(deleteOverlay);
        } catch (Throwable t) {
            deleteOverlay = null;
            deleteCard = null;
            deleteTitle = null;
            deleteDesc = null;
            deleteCancel = null;
            deleteConfirm = null;
        }
    }

    private void playClickSound() {
        try {
            if (soundPool == null || clickSoundId == 0 || !clickSoundLoaded) return;
            float vol = 0.45f;
            soundPool.play(clickSoundId, vol, vol, 1, 0, 1.0f);
        } catch (Throwable ignored) {}
    }

    private void hapticTick(View v) {
        try {
            if (v == null) return;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O_MR1)
                v.performHapticFeedback(HapticFeedbackConstants.TEXT_HANDLE_MOVE);
            else
                v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
        } catch (Throwable ignored) {}
    }

    private void buttonClick(View v) {
        if (v == null) return;

        final float s0 = 1f;
        final float s1 = 0.92f;

        forcedAnim(90, f -> {
            float s = s0 + (s1 - s0) * f;
            v.setScaleX(s);
            v.setScaleY(s);
        }, () -> forcedAnim(110, f -> {
            float s = s1 + (s0 - s1) * f;
            v.setScaleX(s);
            v.setScaleY(s);
        }, () -> {
            v.setScaleX(1f);
            v.setScaleY(1f);
        }));
    }

    private void dismissSlotDeleteOverlay(Runnable after) {
        if (deleteOverlay == null) {
            if (after != null) after.run();
            return;
        }

        final float a0 = deleteOverlay.getAlpha();
        final float y0 = (deleteCard != null) ? deleteCard.getTranslationY() : 0f;
        final float s0 = (deleteCard != null) ? deleteCard.getScaleX() : 1f;

        forcedAnim(170, f -> {
            float inv = 1f - f;
            if (deleteOverlay != null) deleteOverlay.setAlpha(a0 * inv);
            if (deleteCard != null) {
                float s = s0 + (0.94f - s0) * f;
                deleteCard.setScaleX(s);
                deleteCard.setScaleY(s);
                deleteCard.setTranslationY(y0 + 18f * f);
            }
        }, () -> {
            try {
                if (deleteOverlay != null) {
                    deleteOverlay.setVisibility(View.GONE);
                    deleteOverlay.setAlpha(0f);
                }
                if (deleteCard != null) {
                    deleteCard.setScaleX(1f);
                    deleteCard.setScaleY(1f);
                    deleteCard.setTranslationY(0f);
                }
            } catch (Throwable ignored) {}

            if (after != null) after.run();
        });
    }

    private void showConfirmDialog(String caption, String content, String leftText, String rightText,
                                   Runnable onLeft, Runnable onRight) {
        if (requireActivity() == null) return;

        final android.app.Dialog d = new android.app.Dialog(requireActivity(), android.R.style.Theme_Translucent_NoTitleBar);
        d.setCancelable(true);
        d.setCanceledOnTouchOutside(true);

        try {
            d.setContentView(R.layout.dialog_msgbox);

            TextView tvCaption = d.findViewById(R.id.caption);
            TextView tvContent = d.findViewById(R.id.contentText);

            View leftBtn = d.findViewById(R.id.leftButton);
            View rightBtn = d.findViewById(R.id.rightButton);

            TextView tvLeft = d.findViewById(R.id.leftButtText);
            TextView tvRight = d.findViewById(R.id.rightButtText);

            if (tvCaption != null) tvCaption.setText(caption);
            if (tvContent != null) tvContent.setText(content);

            if (tvLeft != null) tvLeft.setText(leftText);
            if (leftBtn != null) leftBtn.setOnClickListener(v -> {
                try { if (onLeft != null) onLeft.run(); } catch (Throwable ignored) {}
                try { d.dismiss(); } catch (Throwable ignored) {}
            });

            if (TextUtils.isEmpty(rightText)) {
                if (rightBtn != null) rightBtn.setVisibility(View.GONE);
            } else {
                if (tvRight != null) tvRight.setText(rightText);
                if (rightBtn != null) rightBtn.setVisibility(View.VISIBLE);
                rightBtn.setOnClickListener(v -> {
                    try { if (onRight != null) onRight.run(); } catch (Throwable ignored) {}
                    try { d.dismiss(); } catch (Throwable ignored) {}
                });
            }

            d.show();
        } catch (Throwable t) {
            try {
                new android.app.AlertDialog.Builder(requireActivity())
                        .setTitle(caption)
                        .setMessage(content)
                        .setNegativeButton(rightText, null)
                        .setPositiveButton(leftText, (dd, which) -> { if (onLeft != null) onLeft.run(); })
                        .show();
            } catch (Throwable ignored) {}
        }
    }

    private void showSlotDeleteOverlay(int slot, String nick) {
        ensureSlotDeleteOverlay();

        if (deleteOverlay == null) {
            showConfirmDialog(
                    "Подтверждение",
                    "Очистить слот №" + slot + "?\n" +
                            "Ник: " + nick + "\n\n" +
                            "Слот будет очищен в лаунчере.\n" +
                            "Персонаж на сервере не удаляется.",
                    "Удалить",
                    "Отмена",
                    () -> clearSlot(slot),
                    null
            );
            return;
        }

        pendingDeleteSlot = slot;

        if (deleteTitle != null) deleteTitle.setText("Очистить слот №" + slot + "?");
        if (deleteDesc != null) {
            deleteDesc.setText(
                    "Ник: " + nick + "\n\n" +
                            "Слот в лаунчере будет очищен.\n" +
                            "Персонаж на сервере не удаляется."
            );
        }

        deleteOverlay.bringToFront();
        deleteOverlay.setVisibility(View.VISIBLE);
        deleteOverlay.setAlpha(0f);

        if (deleteCard != null) {
            deleteCard.setScaleX(0.94f);
            deleteCard.setScaleY(0.94f);
            deleteCard.setTranslationY(18f);
        }

        forcedAnim(200, f -> {
            if (deleteOverlay != null) deleteOverlay.setAlpha(f);
            if (deleteCard != null) {
                float s = 0.94f + (1f - 0.94f) * f;
                deleteCard.setScaleX(s);
                deleteCard.setScaleY(s);
                deleteCard.setTranslationY(18f * (1f - f));
            }
        }, null);
    }

    private boolean isBindChecking(int slot) {
        return launcherPrefs.getBoolean(bindCheckingKey(slot), false);
    }

    private String bindCheckingKey(int slot) {
        slot = clampSlot(slot);
        return (slot == 1) ? KEY_BIND_CHECKING_1 : (slot == 2) ? KEY_BIND_CHECKING_2 : KEY_BIND_CHECKING_3;
    }

    private boolean isRealNick(String nick) {
        String n = safeNick(nick);
        return !TextUtils.isEmpty(n) && !DEFAULT_NICK.equalsIgnoreCase(n);
    }

    private boolean getBindStatus(int slot) {
        return launcherPrefs.getBoolean(bindKey(slot), false);
    }

    private String bindKey(int slot) {
        slot = clampSlot(slot);
        return (slot == 1) ? KEY_BIND_1 : (slot == 2) ? KEY_BIND_2 : KEY_BIND_3;
    }

    private void applyBindLabel(ImageView iv, int slot, String nickRaw) {
        if (iv == null) return;

        String nick = TextUtils.isEmpty(nickRaw) ? DEFAULT_NICK : nickRaw;

        if (!isRealNick(nick)) {
            iv.setVisibility(View.GONE);
            return;
        }

        if (isBindChecking(slot)) {
            iv.setVisibility(View.GONE);
            return;
        }

        boolean bound = getBindStatus(slot);
        iv.setVisibility(bound ? View.VISIBLE : View.GONE);

        if (bound && iv.getAlpha() < 1f) {
            iv.setAlpha(0f);
            forcedAnim(140, f -> iv.setAlpha(f), null);
        }
    }

    private interface FloatUpdate { void update(float f); }
    private interface EndCb { void end(); }

    private void forcedAnim(long durationMs, FloatUpdate update, EndCb end) {
        final long start = SystemClock.uptimeMillis();
        final long d = Math.max(1L, durationMs);
        final TimeInterpolator interp = new AccelerateDecelerateInterpolator();

        Choreographer.getInstance().postFrameCallback(new Choreographer.FrameCallback() {
            @Override public void doFrame(long frameTimeNanos) {
                long now = SystemClock.uptimeMillis();
                float raw = Math.min(1f, Math.max(0f, (now - start) / (float) d));
                float f = interp.getInterpolation(raw);
                if (update != null) update.update(f);
                if (raw < 1f) Choreographer.getInstance().postFrameCallback(this);
                else if (end != null) end.end();
            }
        });
    }

    private String getSlotNickLabel(int slot, String nickRaw) {
        String nick = TextUtils.isEmpty(nickRaw) ? DEFAULT_NICK : nickRaw;
        return isRealNick(nick) ? nick : "Свободно";
    }

    @SuppressLint("SetTextI18n")
    private void updateSlotsListUI() {
        String n1 = getSlotNick(1);
        String n2 = getSlotNick(2);
        String n3 = getSlotNick(3);

        if (slot1Nick != null) slot1Nick.setText(getSlotNickLabel(1, n1));
        if (slot2Nick != null) slot2Nick.setText(getSlotNickLabel(2, n2));
        if (slot3Nick != null) slot3Nick.setText(getSlotNickLabel(3, n3));

        applyBindLabel(slot1Bind, 1, n1);
        applyBindLabel(slot2Bind, 2, n2);
        applyBindLabel(slot3Bind, 3, n3);

        if (slot1Clear != null) slot1Clear.setVisibility(isRealNick(n1) ? View.VISIBLE : View.INVISIBLE);
        if (slot2Clear != null) slot2Clear.setVisibility(isRealNick(n2) ? View.VISIBLE : View.INVISIBLE);
        if (slot3Clear != null) slot3Clear.setVisibility(isRealNick(n3) ? View.VISIBLE : View.INVISIBLE);

        setSlotRowState(slot1, selectedSlot == 1);
        setSlotRowState(slot2, selectedSlot == 2);
        setSlotRowState(slot3, selectedSlot == 3);
        if(lrPanel!=null)lrPanel.refresh();
    }

    private void setSlotRowState(View row, boolean selected) {
        if (row == null) return;
        row.setEnabled(!selected);
        row.setAlpha(selected ? 0.55f : 1.0f);
    }

    private void hideNickOverlay() {
        if (nickOverlay == null) return;

        final float a0 = nickOverlay.getAlpha();
        final float cardA0 = (nickCard != null) ? nickCard.getAlpha() : 1f;
        final float y0 = (nickCard != null) ? nickCard.getTranslationY() : 0f;

        forcedAnim(200, f -> {
            float inv = 1f - f;
            nickOverlay.setAlpha(a0 * inv);
            if (nickCard != null) {
                nickCard.setAlpha(cardA0 * inv);
                nickCard.setTranslationY(y0 + 18f * f);
                nickCard.setScaleX(1f - 0.03f * f);
                nickCard.setScaleY(1f - 0.03f * f);
            }
        }, () -> nickOverlay.setVisibility(View.GONE));
    }

    private void hideNickOverlayInstant() {
        if (nickOverlay != null) {
            nickOverlay.setAlpha(1f);
            nickOverlay.setVisibility(View.GONE);
        }
        if (nickCard != null) {
            nickCard.setAlpha(1f);
            nickCard.setScaleX(1f);
            nickCard.setScaleY(1f);
            nickCard.setTranslationY(0f);
        }
    }

    private void setServerNumberStyle(int serverId) {
        switch (serverId) {
            case 1:
                break;
            case 2:
                break;
            default:
                break;
        }
    }

    public final void openServerSelectionFragment() {
        requireActivity().getSupportFragmentManager()
                .beginTransaction()
                .setCustomAnimations(R.anim.fade_in, R.anim.fade_out, R.anim.fade_in, R.anim.fade_out)
                .replace(R.id.fragmentContainer, new ServerSelectionFragment())
                .addToBackStack(null)
                .commit();
    }

    private void LoadNick() {
        try {
            File externalFilesDir = requireActivity().getExternalFilesDir(null);
            if (externalFilesDir != null) {
                File settingsFile = new File(externalFilesDir, "SAMP/settings.ini");
                Wini w = new Wini(settingsFile);
                String name = w.get("client", "name");
                if (name != null && name.contains("_")) {
                    String[] parts = name.split("_", 2);
                    if (parts.length == 2) {
                    }
                }
                getBinding().tvLoginValue.setText(name);
                w.store();
            }
        } catch (IOException e) {
            e.printStackTrace();
        }
    }

    private void startGameTimer() {
        if (!isAdded() || mMainLayout == null) return;
        final View launchRoot = mMainLayout;
        launchRoot.postDelayed(() -> {
            if (!isAdded() || _binding == null || mMainLayout != launchRoot) return;
            if (Utils.isGameInstalled()) {
                if (!isSlotEmpty(selectedSlot)) { syncNickToClientAndIni(getSlotNick(selectedSlot)); startGame(); }
                else { lrConfirmed=false; if(lrPanel!=null){lrPanel.setBusy(false);lrPanel.showSlots();} createCharacterController.show(selectedSlot); }
            } else { lrConfirmed=false; if(lrPanel!=null)lrPanel.setBusy(false); startLoadGameFiles(); }
        }, 300L);
    }

    @SuppressLint("WrongConstant")
    public final void startGame() {
        com.multirium.mobile.core.BootDiagnostics.mark("Play pressed; launching Samp");
        Intent intent = new Intent(requireContext(), Samp.class);
        intent.putExtras(requireActivity().getIntent());
        intent.putExtra(LrLauncherPanel.EXTRA_CONFIRMED,lrConfirmed && !isSlotEmpty(selectedSlot));
        intent.setFlags(67141632);
        startActivity(intent);
        requireActivity().overridePendingTransition(R.anim.fade_in, R.anim.fade_out);
        requireActivity().finish();
    }

    @SuppressLint("WrongConstant")
    public final void startLoadGameFiles() {
        if (Utils.hasNewCache(requireActivity().getExternalFilesDir(null))) {
            Toast.makeText(requireContext(), "Новый кеш обнаружен. Скачивание старого кеша отключено; проверьте настройки AXIOM.", Toast.LENGTH_LONG).show();
            return;
        }
        requireActivity()
                .getSupportFragmentManager()
                .beginTransaction()
                .setCustomAnimations(
                        R.anim.fade_in,
                        R.anim.fade_out,
                        R.anim.fade_in,
                        R.anim.fade_out
                )
                .replace(R.id.fragmentContainer, new DownloadFilesFragment())
                .commit();
    }

    private String safeStr(String s) { return s == null ? "" : s; }

    private void setLauncherSkin(int skinId) { /* Native skin is applied by MainScreen after game initialization. */ }

    /** Called after the asynchronous servers.json request and after returning from selection. */
    public void refreshLauncherServer(){
        if(_binding==null || !isAdded()) return;
        updateServerUI();
        if(lrPanel!=null)lrPanel.refresh();
    }
    @Override public void onResume(){super.onResume();if(lrPanel!=null){lrPanel.setPlaybackAllowed(true);refreshLauncherServer();}}
    @Override public void onPause(){if(lrPanel!=null)lrPanel.setPlaybackAllowed(false);super.onPause();}
    @Override public void onDestroyView() {
        if(createCharacterController!=null){createCharacterController.dispose();createCharacterController=null;}
        if(lrPanel!=null){lrPanel.setPlaybackAllowed(false);lrPanel=null;}
        deleteOverlay=null;deleteCard=null;deleteTitle=null;deleteDesc=null;deleteCancel=null;deleteConfirm=null;
        mMainLayout=null;lrConfirmed=false;
        super.onDestroyView();_binding=null;
    }

    private void hideSystemUI() {
    }
}