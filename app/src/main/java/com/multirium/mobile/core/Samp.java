package com.multirium.mobile.core;

import android.media.AudioAttributes;
import android.media.SoundPool;
import android.os.Bundle;
import android.os.Process;
import android.util.Log;
import android.view.KeyEvent;
import android.view.View;
import android.widget.FrameLayout;

import androidx.appcompat.app.AppCompatActivity;

import com.joom.paranoid.Obfuscate;
import com.multirium.mobile.GUIManager;
import com.multirium.mobile.gui.network.ServerGuiManager;
import com.multirium.mobile.gui.auth.SpawnSelector;
import com.multirium.mobile.gui.speedometr.Speedometr;
import com.multirium.mobile.gui.chat.Chat;
import com.multirium.mobile.R;
import com.multirium.mobile.gui.hud.HudManager;
import com.multirium.mobile.gui.web_ui.WebUIManager;
import com.multirium.mobile.launcher.MainScreen;

import org.json.JSONObject;

import java.io.UnsupportedEncodingException;

import kotlin.jvm.internal.Intrinsics;

@Obfuscate
public class Samp extends GTASA implements HeightProvider.HeightListener {
    public static final Companion Companion = new Companion();
    private static final String TAG = "EUROPA MOBILE";
    private static Samp instance;
    public com.multirium.mobile.launcher.util.SelectedGameServer selectedServer;
    private ServerGuiManager serverGui;
    private com.multirium.mobile.gui.network.QuickMenuGui quickMenu;
    private com.multirium.mobile.gui.music.MusicPlayerGui musicPlayer;
    public void toggleMusicPlayer(){runOnUiThread(()->{if(!exitRequested&&musicPlayer!=null){closeQuickMenu();musicPlayer.toggle();}});}
    public void toggleQuickMenu(){if(!exitRequested&&quickMenu!=null)quickMenu.toggle();}
    public void closeQuickMenu(){if(quickMenu!=null)quickMenu.back();}
    private com.multirium.mobile.gui.network.TabGui tabGui;
    public void toggleTab(){runOnUiThread(()->{if(!exitRequested&&tabGui!=null)tabGui.toggle();});}
    public com.multirium.mobile.gui.recorder.RecorderUi recorderUi;
    // GTA SA native globals are initialized once per process.
    private long recorderExitDeadline;
    private boolean exitRequested; // accessed on the UI thread only

    public native void sendServerGuiPacket(int id, byte[] payload);

    private final java.util.concurrent.atomic.AtomicReference<byte[]> latestInteractionProjection = new java.util.concurrent.atomic.AtomicReference<>();
    private final java.util.concurrent.atomic.AtomicBoolean interactionProjectionPosted = new java.util.concurrent.atomic.AtomicBoolean();
    private void postInteractionProjection() {
        if (!interactionProjectionPosted.compareAndSet(false,true)) return;
        runOnUiThread(() -> {
            byte[] latest = latestInteractionProjection.getAndSet(null);
            interactionProjectionPosted.set(false);
            if (!exitRequested && serverGui != null && latest != null) serverGui.receive(73, latest);
            if (latestInteractionProjection.get()!=null) postInteractionProjection();
        });
    }
    public void onServerGuiPacket(int id, byte[] payload) {
        if (id==73) { latestInteractionProjection.set(payload); postInteractionProjection(); return; }
        runOnUiThread(() -> { if (!exitRequested && serverGui != null) serverGui.receive(id, payload); });
    }

    public void requestPhone(){if(!exitRequested&&serverGui!=null)serverGui.requestPhone();}
    public void requestDonate(){if(!exitRequested&&serverGui!=null)serverGui.requestDonate();}
    public void requestInventory(){if(!exitRequested&&serverGui!=null)serverGui.requestInventory();}
    public void requestVehicleRadial(){if(!exitRequested&&serverGui!=null)serverGui.requestVehicleRadial();}
    public void closeVehicleRadial(){if(!exitRequested&&serverGui!=null)serverGui.closeVehicleRadial();}
    public void resetServerGui() {
        runOnUiThread(() -> { com.multirium.mobile.gui.dialogs.Dialog.closeAuthOnDisconnect(); if(mChat!=null)mChat.resetBinder(); if (!exitRequested && serverGui != null) serverGui.reset(); if(tabGui!=null)tabGui.close(); closeQuickMenu(); if(musicPlayer!=null)musicPlayer.resetSession(); });
    }
    private FrameLayout mBackUILayout = null;
    private FrameLayout mMainMenuRoot = null;
    private HeightProvider mHeightProvider;
    public static AppCompatActivity activity;
    public HudManager mHudManager;
    public Speedometr mSpeedometr;
    public Chat mChat;
    private SpawnSelector mSpawnSelector = null;
    private WebUIManager webUIManager;
    public static SoundPool soundPool;
    public MainScreen mMainScreen;

    public static Samp getInstance() {
        return instance;
    }

    public static final AppCompatActivity getActivity() {
        return Companion.getActivity();
    }

    private void showLoadingScreen() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                JSONObject data = new JSONObject();
                try {
                    data.put("o", 2);
                } catch (Exception e) {
                    e.printStackTrace();
                }
                GUIManager.receiveUIpacket(1, data);
            }
        });
    }

    private void updateLoadingScreen() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                JSONObject data = new JSONObject();
                try {
                    data.put("loading", "Загрузка игры...");
                } catch (Exception e) {
                    e.printStackTrace();
                }
                GUIManager.receiveUIpacket(1, data);
            }
        });
    }

    public Speedometr getSpeedometr() {
        return this.mSpeedometr;
    }


    public void SetInterfaceWebUI(String url) {
        runOnUiThread(() -> {
            webUIManager.SetInterfaceWebUI(url);
        });
    }


    private void hideLoadingScreen() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                mMainScreen.show();
                JSONObject data = new JSONObject();
                try {
                    data.put("o", 1);
                } catch (Exception e) {
                    e.printStackTrace();
                }
                GUIManager.receiveUIpacket(1, data);
            }
        });
    }

    public native void sendSpawnClick(int id);

    public void setPauseState(boolean pause) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                FrameLayout mAndroidUI = findViewById(R.id.ui_layout);
                mAndroidUI.setVisibility(pause ? View.GONE : View.VISIBLE);
                if (!pause) mAndroidUI.post(() -> {
                    if (mHudManager != null && mAndroidUI.isShown()) mHudManager.applyInterfaceStyle();
                });
            }
        });
    }

    public FrameLayout getBackUILayout() {
        return this.mBackUILayout;
    }

    public void exitGame() {
        // JNI can call this from the engine thread. Keep Activity operations on UI.
        runOnUiThread(() -> {
            if (exitRequested) return;
            if(recorderUi!=null && com.multirium.mobile.gui.recorder.RecorderService.state!=0) {
                long now=android.os.SystemClock.elapsedRealtime();
                if(recorderExitDeadline==0) { recorderExitDeadline=now+60000; recorderUi.stop(); }
                if(now<recorderExitDeadline) { new android.os.Handler(android.os.Looper.getMainLooper()).postDelayed(this::exitGame,300); return; }
            }
            if(recorderUi!=null)recorderUi.dispose();
            exitRequested = true;
            Log.i(TAG, "Full game exit, pid=" + Process.myPid());
            // The current native engine has no supported in-process restart.
            // Remove the task first, then let Android release the whole process.
            try {
                finishAndRemoveTask();
            } finally {
                Process.killProcess(Process.myPid());
            }
        });
    }

    private native void onInputEnd(byte[] str);

    public void OnInputEnd(String str) {
        byte[] toReturn = null;
        try {
            toReturn = str.getBytes("windows-1251");
        } catch (UnsupportedEncodingException e) {
            e.printStackTrace();
        }

        try {
            onInputEnd(toReturn);
        } catch (UnsatisfiedLinkError e5) {
            Log.e(TAG, e5.getMessage());
        }
    }

    @Override
    public void onCreate(Bundle savedInstanceState) {
        Log.i(TAG, "**** onCreate");
        Companion companion = Companion;
        companion.setActivity(this);
        super.onCreate(savedInstanceState);
        instance = this;
        selectedServer = com.multirium.mobile.launcher.util.SelectedGameServer.read(this);

        soundPool = new SoundPool.Builder()
                .setMaxStreams(8)
                .setAudioAttributes(
                        new AudioAttributes.Builder()
                                .setUsage(AudioAttributes.USAGE_GAME)
                                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                                .build()
                )
                .build();

        mBackUILayout = findViewById(R.id.ui_layout);
        mMainMenuRoot = findViewById(R.id.main_fl_root);
        webUIManager = new WebUIManager(this);

        mChat = new Chat(this);

        mSpawnSelector = new SpawnSelector(this);

        recorderUi = new com.multirium.mobile.gui.recorder.RecorderUi(this);
        mHudManager = new HudManager(this);
        mSpeedometr = new Speedometr(this);
        mMainScreen = new MainScreen(this);

        GUIManager.setup(this, mBackUILayout, mMainMenuRoot);
        serverGui = new ServerGuiManager(this, mBackUILayout);
        quickMenu = new com.multirium.mobile.gui.network.QuickMenuGui(this,mBackUILayout);
        musicPlayer = new com.multirium.mobile.gui.music.MusicPlayerGui(this,mBackUILayout);
        tabGui = new com.multirium.mobile.gui.network.TabGui(this,mBackUILayout);

        showLoadingScreen();
        updateLoadingScreen();
        try {
            initializeSAMP();
        } catch (UnsatisfiedLinkError e5) {
            Log.e(TAG, e5.getMessage());
        }
    }

    private native void initializeSAMP();

    @Override
    public void onStart() {
        Log.i(TAG, "**** onStart");
        super.onStart();
    }

    @Override
    public void onRestart() {
        Log.i(TAG, "**** onRestart");
        super.onRestart();
    }

    public void ShowSpawn(int home, int fraction) { runOnUiThread(() -> { mSpawnSelector.show(home != 0, fraction != 0); mHudManager.viewGroup.setVisibility(View.GONE); });}
    public void HideSpawn() { runOnUiThread(() -> { mSpawnSelector.hide(); mHudManager.viewGroup.setVisibility(View.VISIBLE); });}

    @Override
    public void onResume() {
        Log.i(TAG, "**** onResume");
        super.onResume();
        if(mMainScreen!=null)mMainScreen.setLauncherPlayback(true);
    }

    public native void onEventBackPressed();

    @Override
    public void onBackPressed() {
        if(com.multirium.mobile.gui.dialogs.Dialog.handleAuthBack())return;
        if(musicPlayer!=null&&musicPlayer.close())return;
        if(com.multirium.mobile.gui.main_menu.MenuMap.back())return;
        if(serverGui!=null&&serverGui.backNpc())return;
        if(quickMenu!=null&&quickMenu.back())return;
        if(tabGui!=null&&tabGui.back())return;
        if(serverGui!=null&&serverGui.backStyling())return;
        if(serverGui!=null&&serverGui.backTuning())return;
        if(serverGui!=null&&serverGui.backDealer())return;
        if(serverGui!=null&&serverGui.backPhone())return;
        if(serverGui!=null&&serverGui.backDonate())return;
        if(serverGui!=null&&serverGui.backInventory())return;
        if(serverGui!=null&&serverGui.backVehicleRadial())return;
        if(recorderUi!=null && recorderUi.back())return;
        if(mMainScreen!=null&&mMainScreen.handleLauncherBack())return;
        super.onBackPressed();
        onEventBackPressed();
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if(musicPlayer!=null&&musicPlayer.isOpen()){if(musicPlayer.handleKey(event))return true;return super.dispatchKeyEvent(event);}
        if(quickMenu!=null&&quickMenu.handleKey(event))return true;
        if(serverGui!=null && serverGui.handlePhoneKey(event)) return true;
        if(tabGui!=null && tabGui.handleKey(event)) return true;
        return super.dispatchKeyEvent(event);
    }

    @Override
    public boolean onKeyDown(int keyCode, KeyEvent event) {
        if (keyCode == KeyEvent.KEYCODE_BACK) {
            if(com.multirium.mobile.gui.dialogs.Dialog.handleAuthBack())return true;
            if(musicPlayer!=null&&musicPlayer.close())return true;
            if(serverGui!=null&&serverGui.backNpc())return true;
            if(tabGui!=null&&tabGui.back())return true;
            if(serverGui!=null&&serverGui.backStyling())return true;
            if(serverGui!=null&&serverGui.backTuning())return true;
            if(serverGui!=null&&serverGui.backDealer())return true;
            if(serverGui!=null&&serverGui.backPhone())return true;
            if(serverGui!=null&&serverGui.backDonate())return true;
            if(serverGui!=null&&serverGui.backInventory())return true;
            if(serverGui!=null&&serverGui.backVehicleRadial())return true;
            if(recorderUi!=null && recorderUi.back())return true;
            if(mMainScreen!=null&&mMainScreen.handleLauncherBack())return true;
            onEventBackPressed();
        }
        return super.onKeyDown(keyCode, event);
    }

    @Override
    public void onPause() {
        Log.i(TAG, "**** onPause");
        if(musicPlayer!=null)musicPlayer.pauseForActivity();
        if(mMainScreen!=null)mMainScreen.setLauncherPlayback(false);
        super.onPause();
    }

    @Override
    public void onStop() {
        Log.i(TAG, "**** onStop");
        if(recorderUi!=null)recorderUi.onStop();
        super.onStop();
    }

    @Override
    public void onDestroy() {
        // Also handle a task removed from Recents or an actual Activity destruction.
        // Merely going to Home calls onPause/onStop, not this path.
        if(recorderUi!=null)recorderUi.dispose();
        exitRequested = true;
        Log.i(TAG, "Game Activity destroyed; retire native process, pid=" + Process.myPid());
        try {
            if(quickMenu!=null){quickMenu.back();quickMenu=null;}
            if(musicPlayer!=null){musicPlayer.dispose();musicPlayer=null;}
            if(tabGui!=null){tabGui.close();tabGui=null;}
            if(mChat!=null)mChat.resetBinder();
            if (serverGui != null) { serverGui.reset(); serverGui = null; }
            if (mMainScreen != null) mMainScreen.disposeLauncher();
        } finally {
            try {
                super.onDestroy();
            } finally {
                Process.killProcess(Process.myPid());
            }
        }
    }

    @Override public void onActivityResult(int request,int result,android.content.Intent data) {
        if(musicPlayer!=null&&musicPlayer.activityResult(request,result,data))return;
        if(recorderUi!=null && recorderUi.activityResult(request,result,data))return;
        super.onActivityResult(request,result,data);
    }
    @Override public void onRequestPermissionsResult(int request,String[] permissions,int[] results) {
        super.onRequestPermissionsResult(request,permissions,results);
        if(recorderUi!=null)recorderUi.permissionResult(request);
    }
    @Override
    protected void systemCleanup() {
        // NvEventQueueActivity invokes this from onDestroy. There is no verified
        // native thread join / restart contract; on terminal shutdown the OS
        // reclaims native memory, EGL, sockets and media handles with the process.
        if (!exitRequested) super.systemCleanup();
    }

    @Override
    public void onHeightChanged(int orientation, int height) {
    }

    public static final class Companion {
        public static final Companion INSTANCE = new Companion();

        private Companion() {
        }

        public final native void nativeDisconnect();

        public final AppCompatActivity getActivity() {
            AppCompatActivity appCompatActivity = activity;
            if (appCompatActivity != null) {
                return appCompatActivity;
            }
            Intrinsics.throwUninitializedPropertyAccessException("activity");
            return null;
        }

        public final void setActivity(AppCompatActivity appCompatActivity) {
            Intrinsics.checkNotNullParameter(appCompatActivity, "<set-?>");
            activity = appCompatActivity;
        }
    }
}