package com.samp.mobile.game;

import android.animation.Animator;
import android.animation.AnimatorListenerAdapter;
import android.animation.ObjectAnimator;
import android.graphics.Matrix;
import android.graphics.SurfaceTexture;
import android.media.MediaExtractor;
import android.media.MediaFormat;
import android.media.MediaPlayer;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.KeyEvent;
import android.view.LayoutInflater;
import android.view.Surface;
import android.view.TextureView;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.LinearInterpolator;
import android.widget.ImageView;
import android.widget.ProgressBar;
import android.widget.TextView;

import androidx.annotation.NonNull;

import com.google.firebase.crashlytics.FirebaseCrashlytics;
import com.joom.paranoid.Obfuscate;
import com.samp.mobile.R;
import com.samp.mobile.game.ui.AttachEdit;
import com.samp.mobile.game.ui.CefManager;
import com.samp.mobile.game.ui.CustomKeyboard;
import com.samp.mobile.game.ui.LoadingScreen;
import com.samp.mobile.game.ui.dialog.DialogManager;
import com.samp.mobile.launcher.util.SharedPreferenceCore;

import java.io.UnsupportedEncodingException;
import java.nio.charset.StandardCharsets;

@Obfuscate
public class SAMP extends GTASA implements CustomKeyboard.InputListener, HeightProvider.HeightListener {
    private static final String TAG = "SAMP";
    private static final String PREF_BGM_MUTED = "BGM_MUTED";
    private static final long CONNECT_FALLBACK_TIMEOUT_MS = 12000L;
    private static SAMP instance;

    private CustomKeyboard mKeyboard;
    private DialogManager mDialog;
    private HeightProvider mHeightProvider;

    private AttachEdit mAttachEdit;
    private LoadingScreen mLoadingScreen;
    private CefManager mCef;

    // Lớp phủ Video Loading sau khi bấm VÀO CHƠI
    private View mCinematicOverlay;
    private TextureView mLoadingVideoView;
    private MediaPlayer mLoadingVideoPlayer;
    private Surface mLoadingVideoSurface;
    private boolean mLoadingVideoHasAudio = false;
    private MediaPlayer mLoadingBgmPlayer;
    private ImageView mLoadingVinyl;
    private TextView mLoadingMusicState;
    private ObjectAnimator mLoadingVinylAnim;
    private ProgressBar mLoadingProgress;
    private TextView mLoadingPercent;
    private TextView mLoadingStatus;
    private boolean mLoadingMuted = false;
    private boolean mLoadingHidden = false;
    private boolean mWaitingForServer = false;
    private int mSimulatedProgress = 12;
    private final Handler mLoadingHandler = new Handler(Looper.getMainLooper());

    private final Runnable mLoadingFallback = new Runnable() {
        @Override
        public void run() {
            fadeOutCinematicOverlay();
        }
    };

    private final Runnable mProgressTicker = new Runnable() {
        @Override
        public void run() {
            if (mLoadingHidden || mCinematicOverlay == null) return;
            int cap = mWaitingForServer ? 96 : 84;
            if (mSimulatedProgress < cap) {
                mSimulatedProgress = Math.min(cap, mSimulatedProgress + (mWaitingForServer ? 2 : 4));
                if (mLoadingProgress != null) mLoadingProgress.setProgress(mSimulatedProgress);
                if (mLoadingPercent != null) mLoadingPercent.setText(mSimulatedProgress + "%");
                if (mLoadingStatus != null) {
                    if (mWaitingForServer) {
                        if (mSimulatedProgress < 92) {
                            mLoadingStatus.setText("Đang kết nối đến máy chủ ViceRP-VN...");
                        } else {
                            mLoadingStatus.setText("Đang đồng bộ dữ liệu đăng nhập...");
                        }
                    } else if (mSimulatedProgress < 45) {
                        mLoadingStatus.setText("Đang nạp tài nguyên thành phố...");
                    } else {
                        mLoadingStatus.setText("Đang khởi tạo thế giới ViceRP-VN...");
                    }
                }
                mLoadingHandler.postDelayed(this, mWaitingForServer ? 500 : 420);
            }
        }
    };

    public native void sendDialogResponse(int i, int i2, int i3, byte[] str);
    public native void nativeOnCefEvent(String eventName, String payload);

    public static SAMP getInstance() {
        return instance;
    }

    private void showTab() {
    }

    private void hideTab() {
    }

    private void setTab(int id, String name, int score, int ping) {
    }

    private void clearTab() {
    }

    private void showLoadingScreen() {
    }

    // Được gọi khi GTA nạp xong tài nguyên cục bộ -> giữ video loading để che bãi biển trong lúc connect server
    private void hideLoadingScreen() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (mLoadingScreen != null) {
                    mLoadingScreen.hide();
                }
                if (mLoadingHidden || mCinematicOverlay == null) return;

                if (!mWaitingForServer) {
                    mWaitingForServer = true;
                    if (mSimulatedProgress < 88) {
                        mSimulatedProgress = 88;
                    }
                    if (mLoadingProgress != null) mLoadingProgress.setProgress(mSimulatedProgress);
                    if (mLoadingPercent != null) mLoadingPercent.setText(mSimulatedProgress + "%");
                    if (mLoadingStatus != null) mLoadingStatus.setText("Đang kết nối đến máy chủ ViceRP-VN...");

                    mLoadingHandler.removeCallbacks(mProgressTicker);
                    mLoadingHandler.postDelayed(mProgressTicker, 450);

                    mLoadingHandler.removeCallbacks(mLoadingFallback);
                    mLoadingHandler.postDelayed(mLoadingFallback, CONNECT_FALLBACK_TIMEOUT_MS);
                }
            }
        });
    }

    // Được gọi ngay khi server kết nối xong và bật bảng nhập mật khẩu (từ C++ hoặc Java showDialog/CEF)
    public void dismissLoadingForLogin() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (mLoadingScreen != null) {
                    mLoadingScreen.hide();
                }
                mLoadingHandler.removeCallbacks(mLoadingFallback);
                fadeOutCinematicOverlay();
            }
        });
    }

    // ===== CEF (WebView Overlay) =====
    public void cefOpen(final String url, final boolean interactive) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (mCef != null) {
                    mCef.open(url, interactive);
                }
                dismissLoadingForLogin();
            }
        });
    }

    public void cefClose() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (mCef != null) {
                    mCef.close();
                }
            }
        });
    }

    public void cefEvalJs(final String js) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (mCef != null) {
                    mCef.evalJs(js);
                }
            }
        });
    }

    private boolean hasAudioTrack(Uri uri) {
        MediaExtractor extractor = new MediaExtractor();
        try {
            extractor.setDataSource(this, uri, null);
            for (int i = 0; i < extractor.getTrackCount(); i++) {
                MediaFormat format = extractor.getTrackFormat(i);
                String mime = format.getString(MediaFormat.KEY_MIME);
                if (mime != null && mime.startsWith("audio/")) {
                    return true;
                }
            }
        } catch (Exception ignored) {
        } finally {
            try { extractor.release(); } catch (Exception ignored) {}
        }
        return false;
    }

    private void showCinematicLoadingOverlay() {
        mLoadingHidden = false;
        mWaitingForServer = false;
        mSimulatedProgress = 12;
        mLoadingMuted = new SharedPreferenceCore().getBoolean(getApplicationContext(), PREF_BGM_MUTED);

        mCinematicOverlay = LayoutInflater.from(this).inflate(R.layout.activity_splash, null, false);
        addContentView(mCinematicOverlay, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT
        ));

        View gpuPlaceholder = mCinematicOverlay.findViewById(R.id.gpu);
        if (gpuPlaceholder != null) gpuPlaceholder.setVisibility(View.GONE);

        View errorPanel = mCinematicOverlay.findViewById(R.id.splash_error_panel);
        if (errorPanel != null) errorPanel.setVisibility(View.GONE);

        mLoadingVideoView = mCinematicOverlay.findViewById(R.id.splash_video);
        mLoadingProgress = mCinematicOverlay.findViewById(R.id.splash_progress);
        mLoadingPercent = mCinematicOverlay.findViewById(R.id.splash_percent);
        mLoadingStatus = mCinematicOverlay.findViewById(R.id.splash_status);
        TextView metaText = mCinematicOverlay.findViewById(R.id.splash_meta);
        if (metaText != null) metaText.setText("ViceRP-VN • Chào mừng bạn trở về thành phố");

        mLoadingVinyl = mCinematicOverlay.findViewById(R.id.splash_vinyl);
        mLoadingMusicState = mCinematicOverlay.findViewById(R.id.splash_music_state);
        View musicPill = mCinematicOverlay.findViewById(R.id.splash_music_pill);

        setupLoadingVideo();
        setupLoadingMusic(musicPill);

        if (mLoadingProgress != null) mLoadingProgress.setProgress(mSimulatedProgress);
        if (mLoadingPercent != null) mLoadingPercent.setText(mSimulatedProgress + "%");
        mLoadingHandler.postDelayed(mProgressTicker, 350);
    }

    private void setupLoadingVideo() {
        final int videoResId = getResources().getIdentifier("bg_loading", "raw", getPackageName());
        if (videoResId != 0) {
            mLoadingVideoHasAudio = hasAudioTrack(Uri.parse("android.resource://" + getPackageName() + "/" + videoResId));
        } else {
            mLoadingVideoHasAudio = false;
        }

        if (mLoadingVideoView == null || videoResId == 0) {
            if (mLoadingVideoView != null) mLoadingVideoView.setVisibility(View.GONE);
            return;
        }
        mLoadingVideoView.setSurfaceTextureListener(new TextureView.SurfaceTextureListener() {
            @Override
            public void onSurfaceTextureAvailable(@NonNull SurfaceTexture surface, int width, int height) {
                startLoadingVideo(surface, width, height, videoResId);
            }

            @Override
            public void onSurfaceTextureSizeChanged(@NonNull SurfaceTexture surface, int width, int height) {
                if (mLoadingVideoPlayer != null) {
                    applyCenterCrop(width, height, mLoadingVideoPlayer.getVideoWidth(), mLoadingVideoPlayer.getVideoHeight());
                }
            }

            @Override
            public boolean onSurfaceTextureDestroyed(@NonNull SurfaceTexture surface) {
                releaseLoadingVideo();
                return true;
            }

            @Override
            public void onSurfaceTextureUpdated(@NonNull SurfaceTexture surface) {
            }
        });
    }

    private void startLoadingVideo(SurfaceTexture surface, final int vw, final int vh, int videoResId) {
        releaseLoadingVideo();
        try {
            mLoadingVideoSurface = new Surface(surface);
            mLoadingVideoPlayer = new MediaPlayer();
            mLoadingVideoPlayer.setDataSource(this, Uri.parse("android.resource://" + getPackageName() + "/" + videoResId));
            mLoadingVideoPlayer.setSurface(mLoadingVideoSurface);
            mLoadingVideoPlayer.setLooping(true);
            float vol = (mLoadingVideoHasAudio && !mLoadingMuted) ? 0.75f : 0f;
            mLoadingVideoPlayer.setVolume(vol, vol);
            mLoadingVideoPlayer.setOnPreparedListener(mp -> {
                if (mLoadingHidden || isFinishing() || isDestroyed()) {
                    releaseLoadingVideo();
                    return;
                }
                applyCenterCrop(vw, vh, mp.getVideoWidth(), mp.getVideoHeight());
                mp.start();
            });
            mLoadingVideoPlayer.prepareAsync();
        } catch (Exception e) {
            Log.w(TAG, "Loading video error: " + e.getMessage());
            releaseLoadingVideo();
        }
    }

    private void applyCenterCrop(int vw, int vh, int vidW, int vidH) {
        if (mLoadingVideoView == null || vw <= 0 || vh <= 0 || vidW <= 0 || vidH <= 0) return;
        float maxScale = Math.max((float) vw / vidW, (float) vh / vidH);
        float sw = vidW * maxScale;
        float sh = vidH * maxScale;
        Matrix m = new Matrix();
        m.setScale(sw / vw, sh / vh);
        m.postTranslate((vw - sw) / 2f, (vh - sh) / 2f);
        mLoadingVideoView.setTransform(m);
    }

    private void setupLoadingMusic(View musicPill) {
        if (musicPill == null) return;
        int bgmResId = 0;
        if (!mLoadingVideoHasAudio) {
            bgmResId = getResources().getIdentifier("bgm_connect", "raw", getPackageName());
            if (bgmResId == 0) {
                bgmResId = getResources().getIdentifier("bgm_loading", "raw", getPackageName());
            }
        }
        if (!mLoadingVideoHasAudio && bgmResId == 0) {
            musicPill.setVisibility(View.GONE);
            return;
        }
        if (mLoadingVinyl != null) {
            mLoadingVinylAnim = ObjectAnimator.ofFloat(mLoadingVinyl, "rotation", 0f, 360f);
            mLoadingVinylAnim.setDuration(6000);
            mLoadingVinylAnim.setRepeatCount(ObjectAnimator.INFINITE);
            mLoadingVinylAnim.setInterpolator(new LinearInterpolator());
        }
        if (!mLoadingVideoHasAudio && bgmResId != 0) {
            try {
                mLoadingBgmPlayer = MediaPlayer.create(this, bgmResId);
                if (mLoadingBgmPlayer != null) {
                    mLoadingBgmPlayer.setLooping(true);
                    mLoadingBgmPlayer.setVolume(0.75f, 0.75f);
                }
            } catch (Exception ignored) {
            }
        }
        applyLoadingAudioState();
        musicPill.setOnClickListener(v -> {
            mLoadingMuted = !mLoadingMuted;
            new SharedPreferenceCore().setBoolean(getApplicationContext(), PREF_BGM_MUTED, mLoadingMuted);
            applyLoadingAudioState();
        });
    }

    private void applyLoadingAudioState() {
        if (mLoadingVideoHasAudio) {
            float vol = mLoadingMuted ? 0f : 0.75f;
            if (mLoadingVideoPlayer != null) {
                try { mLoadingVideoPlayer.setVolume(vol, vol); } catch (Exception ignored) {}
            }
        } else {
            if (mLoadingMuted) {
                if (mLoadingBgmPlayer != null && mLoadingBgmPlayer.isPlaying()) mLoadingBgmPlayer.pause();
            } else {
                if (mLoadingBgmPlayer != null && !mLoadingBgmPlayer.isPlaying()) {
                    try { mLoadingBgmPlayer.start(); } catch (Exception ignored) {}
                }
            }
        }

        if (mLoadingMuted) {
            if (mLoadingVinylAnim != null && mLoadingVinylAnim.isStarted()) mLoadingVinylAnim.pause();
            if (mLoadingMusicState != null) mLoadingMusicState.setText("Đã tắt • Chạm để bật");
        } else {
            if (mLoadingVinylAnim != null) {
                if (!mLoadingVinylAnim.isStarted()) mLoadingVinylAnim.start();
                else mLoadingVinylAnim.resume();
            }
            if (mLoadingMusicState != null) mLoadingMusicState.setText("Đang phát • Chạm để tắt");
        }
    }

    private void fadeOutCinematicOverlay() {
        if (mLoadingHidden || mCinematicOverlay == null) return;
        mLoadingHidden = true;
        mLoadingHandler.removeCallbacks(mProgressTicker);
        mLoadingHandler.removeCallbacks(mLoadingFallback);
        if (mLoadingProgress != null) mLoadingProgress.setProgress(100);
        if (mLoadingPercent != null) mLoadingPercent.setText("100%");
        if (mLoadingStatus != null) mLoadingStatus.setText("Chào mừng bạn đến với ViceRP-VN");

        final View overlay = mCinematicOverlay;
        overlay.animate()
                .alpha(0f)
                .setDuration(350)
                .setListener(new AnimatorListenerAdapter() {
                    @Override
                    public void onAnimationEnd(Animator animation) {
                        releaseLoadingMedia();
                        if (overlay.getParent() instanceof ViewGroup) {
                            ((ViewGroup) overlay.getParent()).removeView(overlay);
                        }
                        mCinematicOverlay = null;
                    }
                })
                .start();
    }

    private void releaseLoadingVideo() {
        if (mLoadingVideoPlayer != null) {
            try {
                if (mLoadingVideoPlayer.isPlaying()) mLoadingVideoPlayer.stop();
                mLoadingVideoPlayer.release();
            } catch (Exception ignored) {
            }
            mLoadingVideoPlayer = null;
        }
        if (mLoadingVideoSurface != null) {
            mLoadingVideoSurface.release();
            mLoadingVideoSurface = null;
        }
    }

    private void releaseLoadingMedia() {
        mLoadingHandler.removeCallbacks(mProgressTicker);
        mLoadingHandler.removeCallbacks(mLoadingFallback);
        releaseLoadingVideo();
        if (mLoadingVinylAnim != null) {
            mLoadingVinylAnim.cancel();
            mLoadingVinylAnim = null;
        }
        if (mLoadingBgmPlayer != null) {
            try {
                if (mLoadingBgmPlayer.isPlaying()) mLoadingBgmPlayer.stop();
                mLoadingBgmPlayer.release();
            } catch (Exception ignored) {
            }
            mLoadingBgmPlayer = null;
        }
    }

    public void setPauseState(boolean pause) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (pause) {
                    mDialog.hideWithoutReset();
                    mAttachEdit.hideWithoutReset();
                } else {
                    if (mDialog.isShow)
                        mDialog.showWithOldContent();
                    if (mAttachEdit.isShow)
                        mAttachEdit.showWithoutReset();
                }
            }
        });
    }

    public void exitGame() {
        releaseLoadingMedia();
        if (mCef != null) mCef.destroy();
        FirebaseCrashlytics.getInstance().setCrashlyticsCollectionEnabled(false);

        finishAndRemoveTask();
        System.exit(0);
    }

    public void showDialog(int dialogId, int dialogTypeId, byte[] bArr, byte[] bArr2, byte[] bArr3, byte[] bArr4) {
        final String caption = new String(bArr, StandardCharsets.UTF_8);
        final String content = new String(bArr2, StandardCharsets.UTF_8);
        final String leftBtnText = new String(bArr3, StandardCharsets.UTF_8);
        final String rightBtnText = new String(bArr4, StandardCharsets.UTF_8);
        runOnUiThread(() -> {
            this.mDialog.show(dialogId, dialogTypeId, caption, content, leftBtnText, rightBtnText);
            dismissLoadingForLogin();
        });
    }

    private native void onInputEnd(byte[] str);

    @Override
    public void OnInputEnd(String str) {
        byte[] toReturn = null;
        try {
            toReturn = str.getBytes("windows-1251");
        } catch (UnsupportedEncodingException e) {
        }

        try {
            onInputEnd(toReturn);
        } catch (UnsatisfiedLinkError e5) {
            Log.e(TAG, e5.getMessage());
        }
    }

    private void showKeyboard() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                Log.d("AXL", "showKeyboard()");
                mKeyboard.ShowInputLayout();
            }
        });
    }

    private void hideKeyboard() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                mKeyboard.HideInputLayout();
            }
        });
    }

    private void showEditObject() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                mAttachEdit.show();
            }
        });
    }

    private void hideEditObject() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                mAttachEdit.hide();
            }
        });
    }

    @Override
    public void onCreate(Bundle savedInstanceState) {
        Log.i(TAG, "**** onCreate");
        super.onCreate(savedInstanceState);

        mKeyboard = new CustomKeyboard(this);
        mDialog = new DialogManager(this);
        mAttachEdit = new AttachEdit(this);
        mLoadingScreen = new LoadingScreen(this);
        mCef = new CefManager(this);

        showCinematicLoadingOverlay();

        instance = this;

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

    @Override
    public void onResume() {
        Log.i(TAG, "**** onResume");
        super.onResume();
        if (!mLoadingHidden) {
            if (mLoadingVideoPlayer != null && !mLoadingVideoPlayer.isPlaying()) {
                try { mLoadingVideoPlayer.start(); } catch (Exception ignored) {}
            }
            if (!mLoadingVideoHasAudio && mLoadingBgmPlayer != null && !mLoadingMuted && !mLoadingBgmPlayer.isPlaying()) {
                try { mLoadingBgmPlayer.start(); } catch (Exception ignored) {}
            }
        }
    }

    public native void onEventBackPressed();

    @Override
    public void onBackPressed() {
        super.onBackPressed();
        onEventBackPressed();
    }

    @Override
    public boolean onKeyDown(int keyCode, KeyEvent event) {
        if (keyCode == KeyEvent.KEYCODE_BACK) {
            onEventBackPressed();
        }
        return super.onKeyDown(keyCode, event);
    }

    @Override
    public void onPause() {
        Log.i(TAG, "**** onPause");
        if (mLoadingVideoPlayer != null && mLoadingVideoPlayer.isPlaying()) mLoadingVideoPlayer.pause();
        if (mLoadingBgmPlayer != null && mLoadingBgmPlayer.isPlaying()) mLoadingBgmPlayer.pause();
        super.onPause();
    }

    @Override
    public void onStop() {
        Log.i(TAG, "**** onStop");
        super.onStop();
    }

    @Override
    public void onDestroy() {
        Log.i(TAG, "**** onDestroy");
        releaseLoadingMedia();
        if (mCef != null) mCef.destroy();
        super.onDestroy();
    }

    @Override
    public void onHeightChanged(int orientation, int height) {
    }
}