package com.multirium.mobile.gui.web_ui;

import static android.content.Context.LAYOUT_INFLATER_SERVICE;

import android.util.Log;
import android.view.Gravity;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.webkit.CookieManager;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.webkit.WebChromeClient;
import android.webkit.WebStorage;
import android.widget.FrameLayout;
import android.widget.ImageButton;

import com.nvidia.devtech.NvEventQueueActivity;
import com.multirium.mobile.R;

import java.util.HashMap;
import java.util.Map;

public class WebUIManager extends AndroidUI {

    private WebView webview;
    ImageButton webexit;
    private CookieManager cookieManager;
    private WebStorage webStorage;

    private static Map<String, String> savedSessions = new HashMap<>();

    public WebUIManager(NvEventQueueActivity nvEventQueueActivity) {
        super(nvEventQueueActivity);
    }

    @Override
    public void onCreateView() {
        if (!isShow()) {
            mView = (ViewGroup) ((LayoutInflater) NvEventQueueActivity.getInstance().getSystemService(LAYOUT_INFLATER_SERVICE)).inflate(R.layout.web_ui, (ViewGroup) null);
            NvEventQueueActivity.getInstance().getAndroidUI().addView(mView, -1, -1);
            FrameLayout.LayoutParams layoutParams = (FrameLayout.LayoutParams) mView.getLayoutParams();
            layoutParams.width = -1;
            layoutParams.height = -1;
            layoutParams.gravity = Gravity.CENTER;
            mView.setLayoutParams(layoutParams);

            webview = mView.findViewById(R.id.web_ui);
            webexit = mView.findViewById(R.id.imageButton63);

            cookieManager = CookieManager.getInstance();
            webStorage = WebStorage.getInstance();

            WebSettings webSettings = webview.getSettings();

            webSettings.setCacheMode(WebSettings.LOAD_DEFAULT);
            webSettings.setLoadsImagesAutomatically(true);
            webSettings.setUseWideViewPort(true);
            webSettings.setLoadWithOverviewMode(true);

            webSettings.setDomStorageEnabled(true);
            webSettings.setDatabaseEnabled(true);
            webSettings.setJavaScriptEnabled(true);

            webSettings.setSavePassword(true);
            webSettings.setSaveFormData(true);

            webSettings.setUserAgentString(getCustomUserAgent());
            webSettings.setMixedContentMode(WebSettings.MIXED_CONTENT_ALWAYS_ALLOW);
            webSettings.setMediaPlaybackRequiresUserGesture(false);

            webSettings.setCacheMode(WebSettings.LOAD_CACHE_ELSE_NETWORK);

            cookieManager.setAcceptCookie(true);
            cookieManager.setAcceptThirdPartyCookies(webview, true);

            webSettings.setAllowFileAccess(true);
            webSettings.setAllowContentAccess(true);
            webSettings.setAllowFileAccessFromFileURLs(true);
            webSettings.setAllowUniversalAccessFromFileURLs(true);

            webSettings.setRenderPriority(WebSettings.RenderPriority.HIGH);

            webview.setLayerType(View.LAYER_TYPE_HARDWARE, null);

            webSettings.setPluginState(WebSettings.PluginState.ON);
            webSettings.setJavaScriptCanOpenWindowsAutomatically(true);
            webSettings.setSupportMultipleWindows(true);

            webview.setWebChromeClient(new CustomWebChromeClient());

            webexit.setOnClickListener(v1 -> {
                super.hideView();
                if (webview != null) {
                    saveCurrentSession();

                    webview.stopLoading();
                    webview.clearCache(true);
                    webview.loadUrl("about:blank");
                }
            });
        }
    }

    public void SetInterfaceWebUI(String url) {
        super.showView();
        isShow();

        mContext.runOnUiThread(() -> {
            if (webview != null) {
                webview.stopLoading();
                webview.loadUrl("about:blank");

                restoreSessionForUrl(url);

                webview.setWebViewClient(new CustomWebViewClient());

                WebSettings webSettings = webview.getSettings();
                webSettings.setUserAgentString(getCustomUserAgent());

                webSettings.setJavaScriptEnabled(true);
                webSettings.setDomStorageEnabled(true);
                webSettings.setDatabaseEnabled(true);
                webSettings.setSavePassword(true);
                webSettings.setSaveFormData(true);
                webSettings.setCacheMode(WebSettings.LOAD_CACHE_ELSE_NETWORK);

                webview.loadUrl(url);
            }
        });
    }

    private String getCustomUserAgent() {
        return "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36";
    }

    private void saveCurrentSession() {
        if (webview != null && webview.getUrl() != null) {
            String currentUrl = webview.getUrl();

            savedSessions.put(currentUrl, webview.getTitle() != null ? webview.getTitle() : currentUrl);

            cookieManager.flush();
        }
    }

    private void restoreSessionForUrl(String url) {
        if (savedSessions.containsKey(url)) {
        }
    }

    private class CustomWebViewClient extends WebViewClient {
        @Override
        public boolean shouldOverrideUrlLoading(WebView view, String url) {
            view.loadUrl(url);
            return true;
        }

        @Override
        public void onPageFinished(WebView view, String url) {
            super.onPageFinished(view, url);

            saveCurrentSession();
        }

        @Override
        public void onReceivedError(WebView view, int errorCode, String description, String failingUrl) {
            if (errorCode == ERROR_CONNECT || errorCode == ERROR_HOST_LOOKUP) {
                view.loadUrl("javascript:window.location.reload(true)");
            }
        }
    }

    private class CustomWebChromeClient extends WebChromeClient {
        @Override
        public void onPermissionRequest(android.webkit.PermissionRequest request) {
            String[] resources = request.getResources();
            request.grant(resources);
        }
    }

    public void clearCacheKeepLogins() {
        if (webview != null) {
            webview.clearCache(true);
        }
    }

    public void cleanup() {
        if (webview != null) {
            saveCurrentSession();

            webview.stopLoading();
            webview.loadUrl("about:blank");
            webview.destroy();
            webview = null;
        }
    }

    public static Map<String, String> getSavedSessions() {
        return new HashMap<>(savedSessions);
    }

    public static void clearSavedSessions() {
        savedSessions.clear();
    }
}