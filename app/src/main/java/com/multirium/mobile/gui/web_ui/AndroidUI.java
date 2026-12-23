package com.multirium.mobile.gui.web_ui;

import android.util.Log;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewManager;
import android.view.ViewPropertyAnimator;

import com.nvidia.devtech.NvEventQueueActivity;

import com.multirium.mobile.R;

public abstract class AndroidUI {
    public NvEventQueueActivity mContext;
    protected ViewGroup mView;

    public static int durationUI = 500;

    public AndroidUI(NvEventQueueActivity nvEventQueueActivity) {
        mContext = nvEventQueueActivity;
    }

    public boolean isShow() {
        return mView != null;
    }

    public void showView() {
        mContext.runOnUiThread(() -> {
            if (!isShow()) {
                onCreateView();
                transactionShow().start();
            } else if (mView.getTag(R.id.softproject) != null) {
                mView.clearAnimation();
                onDestroyView();
                onCreateView();
                transactionShow().start();
            }
        });
    }

    public void hideView() {
        mContext.runOnUiThread(() -> {
            if (isShow() && mView.getTag(R.id.softproject) == null) {
                mView.setTag(R.id.softproject, "zalupa");
                transactionHide().withEndAction(() -> {
                    if (AndroidUI.this.mView != null && AndroidUI.this.mView.getParent() != null) {
                        NvEventQueueActivity.getInstance().getAndroidUI().post(() -> {
                            if (AndroidUI.this.mView != null && AndroidUI.this.mView.getParent() != null) {
                                NvEventQueueActivity.getInstance().runOnUiThread(() -> {
                                    if (AndroidUI.this.mView != null && AndroidUI.this.mView.getParent() != null) {
                                        AndroidUI.this.onDestroyView();
                                    }
                                });
                            }
                        });
                    }
                }).start();
            }
        });
    }

    public ViewPropertyAnimator transactionShow() {
        Log.i("redcat", "transactionShow();");
        mView.clearAnimation();
        mView.setAlpha(0.0f);
        mView.setVisibility(View.VISIBLE);
        return mView.animate().alpha(1.0f).setDuration(durationUI);
    }

    public ViewPropertyAnimator transactionHide() {
        Log.i("redcat", "transactionHide();");
        mView.clearAnimation();
        mView.setAlpha(1.0f);
        mView.setVisibility(View.GONE);
        return mView.animate().alpha(0.0f).setDuration(durationUI);
    }

    public void onCreateView() {
        if (!isShow()) {
            System.out.println("Define your own onCreateView");
        }
    }

    public void onDestroyView() {
        if (isShow() && mView.getParent() != null) {
            ((ViewManager) mView.getParent()).removeView(mView);
        }
        mView = null;
    }
}