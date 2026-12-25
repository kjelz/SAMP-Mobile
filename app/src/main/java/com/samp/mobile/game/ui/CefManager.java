package com.samp.mobile.game.ui;

import android.annotation.SuppressLint;
import android.content.Context;
import android.graphics.Color;
import android.graphics.RectF;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.InputMethodManager;
import android.webkit.JavascriptInterface;
import android.webkit.WebChromeClient;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.FrameLayout;

import com.samp.mobile.game.SAMP;

import java.util.ArrayList;
import java.util.List;

public class CefManager {
    private final SAMP mActivity;
    private WebView mWebView;
    private boolean mPageLoaded = false;
    private boolean mInteractive = true;
    private String mCurrentUrl = "";
    private final List<String> mPendingJs = new ArrayList<>();

    // Vùng chạm riêng cho nút tròn mở Menu trên hud.html khi đang ở chế độ xuyên chạm
    private final RectF mHudTouchZone = new RectF();
    private boolean mTrackingHudTouch = false;

    public CefManager(SAMP activity) {
        mActivity = activity;
    }

    private boolean isInsideHudTouchZone(float x, float y) {
        return !mHudTouchZone.isEmpty() && mHudTouchZone.contains(x, y);
    }

    @SuppressLint({"SetJavaScriptEnabled", "ClickableViewAccessibility"})
    private void ensureWebView() {
        if (mWebView != null) return;

        mWebView = new WebView(mActivity) {
            @Override
            public boolean dispatchTouchEvent(MotionEvent ev) {
                if (!mInteractive) {
                    int action = ev.getActionMasked();
                    if (action == MotionEvent.ACTION_DOWN) {
                        mTrackingHudTouch = isInsideHudTouchZone(ev.getX(), ev.getY());
                        if (!mTrackingHudTouch) return false;
                    } else if (!mTrackingHudTouch) {
                        return false;
                    }
                    boolean handled = super.dispatchTouchEvent(ev);
                    if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                        mTrackingHudTouch = false;
                    }
                    return handled;
                }
                return super.dispatchTouchEvent(ev);
            }

            @Override
            public boolean onTouchEvent(MotionEvent event) {
                if (!mInteractive && !mTrackingHudTouch) return false;
                return super.onTouchEvent(event);
            }

            @Override
            public boolean onGenericMotionEvent(MotionEvent event) {
                if (!mInteractive) return false;
                return super.onGenericMotionEvent(event);
            }

            @Override
            public boolean onHoverEvent(MotionEvent event) {
                if (!mInteractive) return false;
                return super.onHoverEvent(event);
            }
        };

        mWebView.setBackgroundColor(Color.TRANSPARENT);
        mWebView.setLayerType(View.LAYER_TYPE_HARDWARE, null);
        mWebView.setOverScrollMode(View.OVER_SCROLL_NEVER);
        mWebView.setVisibility(View.GONE);

        WebSettings ws = mWebView.getSettings();
        ws.setJavaScriptEnabled(true);
        ws.setDomStorageEnabled(true);
        ws.setAllowFileAccess(true);
        ws.setAllowContentAccess(true);
        ws.setCacheMode(WebSettings.LOAD_DEFAULT);
        ws.setMediaPlaybackRequiresUserGesture(false);

        mWebView.setWebChromeClient(new WebChromeClient());
        mWebView.setWebViewClient(new WebViewClient() {
            @Override
            public void onPageFinished(WebView view, String url) {
                super.onPageFinished(view, url);
                if ("about:blank".equals(url)) return;
                mPageLoaded = true;
                flushPendingJs();
            }
        });

        mWebView.addJavascriptInterface(new JsBridge(), "samp");

        mActivity.addContentView(mWebView, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT
        ));
    }

    private String resolveUrl(String rawUrl) {
        if (rawUrl == null || rawUrl.isEmpty()) return "about:blank";
        if (rawUrl.startsWith("http://") || rawUrl.startsWith("https://") || rawUrl.startsWith("file://")) {
            return rawUrl;
        }
        String clean = rawUrl.startsWith("/") ? rawUrl.substring(1) : rawUrl;
        if (!clean.startsWith("cef/")) {
            clean = "cef/" + clean;
        }
        return "file:///android_asset/" + clean;
    }

    public void open(String rawUrl, boolean interactive) {
        mActivity.runOnUiThread(() -> {
            ensureWebView();
            mInteractive = interactive;
            mTrackingHudTouch = false;
            mWebView.setFocusable(interactive);
            mWebView.setFocusableInTouchMode(interactive);
            mWebView.setClickable(interactive);
            mWebView.setLongClickable(interactive);
            mWebView.setVisibility(View.VISIBLE);
            mWebView.bringToFront();

            String targetUrl = resolveUrl(rawUrl);
            if (!targetUrl.equals(mCurrentUrl) || !mPageLoaded) {
                mHudTouchZone.setEmpty();
                mPageLoaded = false;
                mCurrentUrl = targetUrl;
                mWebView.loadUrl(targetUrl);
            }

            if (interactive) {
                mWebView.requestFocus();
            } else {
                mWebView.clearFocus();
                InputMethodManager imm = (InputMethodManager) mActivity.getSystemService(Context.INPUT_METHOD_SERVICE);
                if (imm != null) {
                    imm.hideSoftInputFromWindow(mWebView.getWindowToken(), 0);
                }
                mActivity.hideSystemUI();
            }
        });
    }

    public void evalJs(String jsCode) {
        if (jsCode == null || jsCode.isEmpty()) return;
        mActivity.runOnUiThread(() -> {
            if (mWebView == null || mWebView.getVisibility() != View.VISIBLE) return;
            if (!mPageLoaded) {
                mPendingJs.add(jsCode);
                return;
            }
            mWebView.evaluateJavascript(jsCode, null);
        });
    }

    private void flushPendingJs() {
        if (mWebView == null || mPendingJs.isEmpty()) return;
        for (String js : mPendingJs) {
            mWebView.evaluateJavascript(js, null);
        }
        mPendingJs.clear();
    }

    public void close() {
        mActivity.runOnUiThread(() -> {
            if (mWebView == null) return;
            mPendingJs.clear();
            mHudTouchZone.setEmpty();
            mTrackingHudTouch = false;
            mPageLoaded = false;
            mCurrentUrl = "";
            mInteractive = false;
            mWebView.clearFocus();
            mWebView.loadUrl("about:blank");
            mWebView.setVisibility(View.GONE);

            InputMethodManager imm = (InputMethodManager) mActivity.getSystemService(Context.INPUT_METHOD_SERVICE);
            if (imm != null) {
                imm.hideSoftInputFromWindow(mWebView.getWindowToken(), 0);
            }
            mActivity.hideSystemUI();
        });
    }

    public void destroy() {
        mActivity.runOnUiThread(() -> {
            if (mWebView == null) return;
            mPendingJs.clear();
            mHudTouchZone.setEmpty();
            mTrackingHudTouch = false;
            if (mWebView.getParent() instanceof ViewGroup) {
                ((ViewGroup) mWebView.getParent()).removeView(mWebView);
            }
            mWebView.destroy();
            mWebView = null;
        });
    }

    public boolean isVisible() {
        return mWebView != null && mWebView.getVisibility() == View.VISIBLE;
    }

    private class JsBridge {
        @JavascriptInterface
        public void emit(String eventName, String payload) {
            if (eventName == null) return;
            String safePayload = (payload != null) ? payload : "";
            mActivity.nativeOnCefEvent(eventName, safePayload);
        }

        @JavascriptInterface
        public void close() {
            CefManager.this.close();
        }

        @JavascriptInterface
        public void setHudTouchZone(float left, float top, float right, float bottom) {
            mActivity.runOnUiThread(() -> mHudTouchZone.set(left, top, right, bottom));
        }

        @JavascriptInterface
        public void clearHudTouchZone() {
            mActivity.runOnUiThread(() -> {
                mHudTouchZone.setEmpty();
                mTrackingHudTouch = false;
            });
        }
    }
}