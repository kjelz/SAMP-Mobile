package com.samp.mobile.launcher;

import android.animation.ObjectAnimator;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Matrix;
import android.graphics.SurfaceTexture;
import android.media.MediaExtractor;
import android.media.MediaFormat;
import android.media.MediaPlayer;
import android.net.Uri;
import android.opengl.GLSurfaceView;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;
import android.os.StatFs;
import android.util.Log;
import android.view.Surface;
import android.view.TextureView;
import android.view.View;
import android.view.WindowManager;
import android.view.animation.LinearInterpolator;
import android.widget.ImageView;
import android.widget.ProgressBar;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.NonNull;
import androidx.appcompat.app.AlertDialog;
import androidx.appcompat.app.AppCompatActivity;
import androidx.constraintlayout.widget.ConstraintLayout;
import androidx.core.app.ActivityCompat;
import androidx.core.content.ContextCompat;
import androidx.core.content.FileProvider;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsCompat;
import androidx.core.view.WindowInsetsControllerCompat;

import com.google.firebase.crashlytics.FirebaseCrashlytics;
import com.joom.paranoid.Obfuscate;
import com.samp.mobile.R;
import com.samp.mobile.launcher.config.Config;
import com.samp.mobile.launcher.util.SharedPreferenceCore;
import com.samp.mobile.launcher.util.Util;

import java.io.File;
import java.util.Arrays;
import java.util.HashSet;
import java.util.Locale;
import java.util.Set;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

@Obfuscate
public class SplashActivity extends AppCompatActivity {

    private static final String PREF_BGM_MUTED = "BGM_MUTED";
    private static final long MIN_FREE_BYTES = 200L * 1024L * 1024L;

    private static final Set<String> FORBIDDEN_DIRS = new HashSet<>(Arrays.asList(
            "monetloader", "cleo", "modloader", "scripts", "aml"
    ));

    private static final String[] FORBIDDEN_EXTS = {
            ".lua", ".luac", ".cs", ".csa", ".csi", ".asi", ".cleo"
    };

    private final String[] permissions = Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
            ? new String[]{"android.permission.RECORD_AUDIO"}
            : new String[]{
                    "android.permission.READ_EXTERNAL_STORAGE",
                    "android.permission.WRITE_EXTERNAL_STORAGE",
                    "android.permission.RECORD_AUDIO"
            };

    public int mGpuType;
    SharedPreferences prefs = null;

    private boolean mGpuChecked = false;
    private boolean mNavigating = false;
    private boolean mIsDownloadingData = false;
    private String mGpuLabel = "";

    // UI Loading
    private TextView mStatusText;
    private TextView mPercentText;
    private ProgressBar mProgressBar;
    private TextView mMetaText;
    private View mErrorPanel;

    // Video nền MP4
    private TextureView mVideoView;
    private MediaPlayer mVideoPlayer;
    private Surface mVideoSurface;
    private int mVideoResId = 0;
    private boolean mVideoHasAudio = false;

    // Nhạc loading + đĩa quay
    private MediaPlayer mBgmPlayer;
    private ImageView mVinylView;
    private TextView mMusicStateText;
    private View mMusicPill;
    private ObjectAnimator mVinylAnimator;
    private boolean mBgmMuted = false;
    private int mBgmResId = 0;

    private final ServiceConnection mConnection = new ServiceConnection() {
        public void onServiceConnected(ComponentName componentName, IBinder iBinder) {
            mService = new Messenger(iBinder);
            updateLoadingUI("Đang kiểm tra dữ liệu máy chủ...", 38, "Đối chiếu danh sách tệp R2");
            checkUpdate();
        }

        public void onServiceDisconnected(ComponentName componentName) {
            mService = null;
        }
    };

    public IncomingHandler mInHandler;
    public Messenger mMessenger;
    public Messenger mService;
    private final Handler mUiHandler = new Handler(Looper.getMainLooper());
    private boolean mIsBind;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_splash);
        enableImmersiveFullscreen();

        Config.currentContext = this;
        prefs = getSharedPreferences(getPackageName(), MODE_PRIVATE);

        mStatusText = findViewById(R.id.splash_status);
        mPercentText = findViewById(R.id.splash_percent);
        mProgressBar = findViewById(R.id.splash_progress);
        mMetaText = findViewById(R.id.splash_meta);
        mErrorPanel = findViewById(R.id.splash_error_panel);
        mVideoView = findViewById(R.id.splash_video);
        mVinylView = findViewById(R.id.splash_vinyl);
        mMusicStateText = findViewById(R.id.splash_music_state);
        mMusicPill = findViewById(R.id.splash_music_pill);

        View btnRetry = findViewById(R.id.splash_btn_retry);
        View btnExit = findViewById(R.id.splash_btn_exit);
        if (btnRetry != null) btnRetry.setOnClickListener(v -> retryStartup());
        if (btnExit != null) {
            btnExit.setOnClickListener(v -> {
                FirebaseCrashlytics.getInstance().setCrashlyticsCollectionEnabled(false);
                finishAndRemoveTask();
                System.exit(0);
            });
        }

        mBgmMuted = new SharedPreferenceCore().getBoolean(getApplicationContext(), PREF_BGM_MUTED);
        setupBackgroundVideo();
        setupMusicController();

        mInHandler = new IncomingHandler(Looper.getMainLooper());
        mMessenger = new Messenger(mInHandler);

        startChecks();
    }

    private void enableImmersiveFullscreen() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }

        WindowCompat.setDecorFitsSystemWindows(getWindow(), false);
        WindowInsetsControllerCompat controller =
                WindowCompat.getInsetsController(getWindow(), getWindow().getDecorView());
        if (controller != null) {
            controller.setSystemBarsBehavior(
                    WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            );
            controller.hide(WindowInsetsCompat.Type.systemBars());
        }
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            enableImmersiveFullscreen();
        }
    }

    private void startChecks() {
        hideErrorPanel();
        mIsDownloadingData = false;
        updateLoadingUI("Đang khởi tạo & dọn tệp tạm...", 10, "Chuẩn bị kiểm tra môi trường");

        new Thread(() -> {
            int removedTmp = cleanTempFiles(getExternalFilesDir(null));
            long freeBytes = getFreeStorageBytes();

            runOnUiThread(() -> {
                if (isFinishing() || isDestroyed()) return;

                if (freeBytes < MIN_FREE_BYTES) {
                    long freeMb = Math.max(0L, freeBytes / (1024L * 1024L));
                    showErrorPanel(15, "Không đủ dung lượng trống",
                            "Còn " + freeMb + " MB (cần ít nhất 200 MB)");
                    return;
                }

                if (!Util.isNetworkConnected(Config.currentContext)) {
                    showErrorPanel(20, "Mất kết nối mạng",
                            "Vui lòng bật Wi-Fi hoặc 4G/5G rồi bấm Thử lại");
                    return;
                }

                String tmpInfo = removedTmp > 0 ? ("Đã dọn " + removedTmp + " file tạm • ") : "";
                updateLoadingUI("Đang kiểm tra phần cứng đồ họa...", 28,
                        tmpInfo + String.format(Locale.US, "Khả dụng %.1f GB", freeBytes / (1024.0 * 1024.0 * 1024.0)));

                if (mGpuChecked) {
                    proceedAfterGpu();
                } else {
                    initGpuDetection();
                }
            });
        }).start();
    }

    private void retryStartup() {
        if (!Util.isNetworkConnected(Config.currentContext)) {
            showErrorPanel(20, "Vẫn chưa có kết nối mạng",
                    "Vui lòng kiểm tra Wi-Fi hoặc dữ liệu di động rồi bấm Thử lại");
            return;
        }
        startChecks();
    }

    private void initGpuDetection() {
        GLSurfaceView.Renderer mGlRenderer = new GLSurfaceView.Renderer() {
            @Override
            public void onSurfaceCreated(GL10 gl10, EGLConfig eglConfig) {
                if (mGpuChecked) return;
                mGpuChecked = true;

                UpdateActivity.eGPUType egputype;
                String glGetString = gl10.glGetString(GL10.GL_EXTENSIONS);
                if (glGetString == null) glGetString = "";

                if (glGetString.contains("GL_IMG_texture_compression_pvrtc")) {
                    egputype = UpdateActivity.eGPUType.PVR;
                    mGpuType = 3;
                } else if (glGetString.contains("GL_EXT_texture_compression_dxt1")
                        || glGetString.contains("GL_EXT_texture_compression_s3tc")
                        || glGetString.contains("GL_AMD_compressed_ATC_texture")) {
                    egputype = UpdateActivity.eGPUType.DXT;
                    mGpuType = 1;
                } else {
                    egputype = UpdateActivity.eGPUType.ETC;
                    mGpuType = 2;
                }
                mGpuLabel = egputype.name();
                Log.e("x1y2z", "GPU type: " + mGpuLabel);
                new SharedPreferenceCore().setString(getApplicationContext(), "GPU_TYPE", mGpuLabel);

                runOnUiThread(() -> {
                    if (isFinishing() || isDestroyed()) return;
                    proceedAfterGpu();
                });
            }

            @Override
            public void onSurfaceChanged(GL10 gl10, int i, int i1) {}

            @Override
            public void onDrawFrame(GL10 gl10) {}
        };

        ConstraintLayout gpuLayout = findViewById(R.id.gpu);
        if (gpuLayout != null) {
            gpuLayout.removeAllViews();
            GLSurfaceView mGlSurfaceView = new GLSurfaceView(this);
            mGlSurfaceView.setEGLContextClientVersion(2);
            mGlSurfaceView.setRenderer(mGlRenderer);
            gpuLayout.addView(mGlSurfaceView);
        } else {
            mGpuChecked = true;
            mGpuType = 2;
            mGpuLabel = "ETC";
            proceedAfterGpu();
        }
    }

    private void proceedAfterGpu() {
        updateLoadingUI("Đang kết nối máy chủ dữ liệu...", 34,
                "Đồ họa: " + mGpuLabel + " • Sẵn sàng kiểm tra R2");
        if (isPermissionsGranted()) {
            connectOrCheckUpdate();
        } else {
            ActivityCompat.requestPermissions(SplashActivity.this, permissions, 1);
        }
    }

    private void connectOrCheckUpdate() {
        if (mIsBind && mService != null) {
            checkUpdate();
        } else {
            bindUpdateService();
        }
    }

    private void updateLoadingUI(String status, int percent, String meta) {
        if (mStatusText != null && status != null) mStatusText.setText(status);
        if (mPercentText != null) mPercentText.setText(percent + "%");
        if (mProgressBar != null) mProgressBar.setProgress(percent);
        if (mMetaText != null && meta != null) mMetaText.setText(meta);
    }

    private void showErrorPanel(int percent, String title, String detail) {
        mIsDownloadingData = false;
        updateLoadingUI(title, percent, detail);
        if (mErrorPanel != null) mErrorPanel.setVisibility(View.VISIBLE);
    }

    private void hideErrorPanel() {
        if (mErrorPanel != null) mErrorPanel.setVisibility(View.GONE);
    }

    private long getFreeStorageBytes() {
        try {
            File target = getExternalFilesDir(null);
            if (target == null) target = getFilesDir();
            StatFs stat = new StatFs(target.getPath());
            return stat.getAvailableBytes();
        } catch (Exception e) {
            return Long.MAX_VALUE;
        }
    }

    private int cleanTempFiles(File dir) {
        if (dir == null || !dir.exists() || !dir.isDirectory()) return 0;
        int count = 0;
        File[] children = dir.listFiles();
        if (children == null) return 0;
        for (File child : children) {
            if (child.isDirectory()) {
                count += cleanTempFiles(child);
            } else if (child.getName().toLowerCase(Locale.US).endsWith(".tmp")) {
                if (child.delete()) count++;
            }
        }
        return count;
    }

    // ==================== KIỂM TRA TRACK ÂM THANH VIDEO ====================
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

    // ==================== VIDEO NỀN MP4 ====================
    private void setupBackgroundVideo() {
        mVideoResId = getResources().getIdentifier("bg_loading", "raw", getPackageName());
        if (mVideoResId != 0) {
            Uri videoUri = Uri.parse("android.resource://" + getPackageName() + "/" + mVideoResId);
            mVideoHasAudio = hasAudioTrack(videoUri);
        } else {
            mVideoHasAudio = false;
        }

        if (mVideoView == null || mVideoResId == 0) {
            if (mVideoView != null) mVideoView.setVisibility(View.GONE);
            return;
        }

        mVideoView.setSurfaceTextureListener(new TextureView.SurfaceTextureListener() {
            @Override
            public void onSurfaceTextureAvailable(@NonNull SurfaceTexture surfaceTexture, int width, int height) {
                startBackgroundVideo(surfaceTexture, width, height);
            }

            @Override
            public void onSurfaceTextureSizeChanged(@NonNull SurfaceTexture surfaceTexture, int width, int height) {
                if (mVideoPlayer != null) {
                    applyVideoCenterCrop(width, height, mVideoPlayer.getVideoWidth(), mVideoPlayer.getVideoHeight());
                }
            }

            @Override
            public boolean onSurfaceTextureDestroyed(@NonNull SurfaceTexture surfaceTexture) {
                releaseVideoPlayer();
                return true;
            }

            @Override
            public void onSurfaceTextureUpdated(@NonNull SurfaceTexture surfaceTexture) {}
        });
    }

    private void startBackgroundVideo(SurfaceTexture surfaceTexture, final int viewWidth, final int viewHeight) {
        releaseVideoPlayer();
        try {
            mVideoSurface = new Surface(surfaceTexture);
            mVideoPlayer = new MediaPlayer();
            Uri videoUri = Uri.parse("android.resource://" + getPackageName() + "/" + mVideoResId);
            mVideoPlayer.setDataSource(this, videoUri);
            mVideoPlayer.setSurface(mVideoSurface);
            mVideoPlayer.setLooping(true);
            float vol = (mVideoHasAudio && !mBgmMuted) ? 0.75f : 0f;
            mVideoPlayer.setVolume(vol, vol);
            mVideoPlayer.setOnPreparedListener(mp -> {
                if (isFinishing() || isDestroyed()) {
                    releaseVideoPlayer();
                    return;
                }
                applyVideoCenterCrop(viewWidth, viewHeight, mp.getVideoWidth(), mp.getVideoHeight());
                mp.start();
            });
            mVideoPlayer.prepareAsync();
        } catch (Exception e) {
            Log.w("x1y2z", "Video bg warning: " + e.getMessage());
            releaseVideoPlayer();
        }
    }

    private void applyVideoCenterCrop(int viewWidth, int viewHeight, int videoWidth, int videoHeight) {
        if (mVideoView == null || viewWidth <= 0 || viewHeight <= 0 || videoWidth <= 0 || videoHeight <= 0) return;
        float maxScale = Math.max((float) viewWidth / videoWidth, (float) viewHeight / videoHeight);
        float scaledW = videoWidth * maxScale;
        float scaledH = videoHeight * maxScale;
        Matrix matrix = new Matrix();
        matrix.setScale(scaledW / viewWidth, scaledH / viewHeight);
        matrix.postTranslate((viewWidth - scaledW) / 2f, (viewHeight - scaledH) / 2f);
        mVideoView.setTransform(matrix);
    }

    private void releaseVideoPlayer() {
        if (mVideoPlayer != null) {
            try {
                if (mVideoPlayer.isPlaying()) mVideoPlayer.stop();
                mVideoPlayer.release();
            } catch (Exception ignored) {}
            mVideoPlayer = null;
        }
        if (mVideoSurface != null) {
            mVideoSurface.release();
            mVideoSurface = null;
        }
    }

    // ==================== NHẠC NỀN / TIẾNG VIDEO + ĐĨA QUAY ====================
    private void setupMusicController() {
        mBgmResId = mVideoHasAudio ? 0 : getResources().getIdentifier("bgm_loading", "raw", getPackageName());
        if (mMusicPill == null) return;

        if (!mVideoHasAudio && mBgmResId == 0) {
            mMusicPill.setVisibility(View.GONE);
            return;
        }

        if (mVinylView != null) {
            mVinylAnimator = ObjectAnimator.ofFloat(mVinylView, "rotation", 0f, 360f);
            mVinylAnimator.setDuration(6000);
            mVinylAnimator.setRepeatCount(ObjectAnimator.INFINITE);
            mVinylAnimator.setInterpolator(new LinearInterpolator());
        }

        if (!mVideoHasAudio && mBgmResId != 0) {
            try {
                mBgmPlayer = MediaPlayer.create(this, mBgmResId);
                if (mBgmPlayer != null) {
                    mBgmPlayer.setLooping(true);
                    mBgmPlayer.setVolume(0.75f, 0.75f);
                }
            } catch (Exception e) {
                Log.w("x1y2z", "BGM loading warning: " + e.getMessage());
            }
        }

        applyAudioState();

        mMusicPill.setOnClickListener(v -> {
            mBgmMuted = !mBgmMuted;
            new SharedPreferenceCore().setBoolean(getApplicationContext(), PREF_BGM_MUTED, mBgmMuted);
            applyAudioState();
        });
    }

    private void applyAudioState() {
        if (mVideoHasAudio) {
            float vol = mBgmMuted ? 0f : 0.75f;
            if (mVideoPlayer != null) {
                try { mVideoPlayer.setVolume(vol, vol); } catch (Exception ignored) {}
            }
        } else {
            if (mBgmMuted) {
                if (mBgmPlayer != null && mBgmPlayer.isPlaying()) mBgmPlayer.pause();
            } else {
                if (mBgmPlayer != null && !mBgmPlayer.isPlaying()) {
                    try { mBgmPlayer.start(); } catch (Exception ignored) {}
                }
            }
        }

        if (mBgmMuted) {
            if (mVinylAnimator != null && mVinylAnimator.isStarted()) mVinylAnimator.pause();
            if (mMusicStateText != null) mMusicStateText.setText("Đã tắt • Chạm để bật");
        } else {
            if (mVinylAnimator != null) {
                if (!mVinylAnimator.isStarted()) mVinylAnimator.start();
                else mVinylAnimator.resume();
            }
            if (mMusicStateText != null) mMusicStateText.setText("Đang phát • Chạm để tắt");
        }
    }

    private void releaseBgmPlayer() {
        if (mVinylAnimator != null) {
            mVinylAnimator.cancel();
            mVinylAnimator = null;
        }
        if (mBgmPlayer != null) {
            try {
                if (mBgmPlayer.isPlaying()) mBgmPlayer.stop();
                mBgmPlayer.release();
            } catch (Exception ignored) {}
            mBgmPlayer = null;
        }
    }

    // ==================== ANTI-CHEAT ====================
    private void runAntiCheatAndGoHome() {
        updateLoadingUI("Đang kiểm tra bảo mật Anti-Cheat...", 90, "Quét tệp & thư mục không hợp lệ");
        final Context appContext = getApplicationContext();
        new Thread(() -> {
            long start = System.currentTimeMillis();
            int removed = 0;
            try {
                File extFiles = appContext.getExternalFilesDir(null);
                if (extFiles != null) removed += cleanDirectoryRecursive(extFiles);
                File[] mediaDirs = appContext.getExternalMediaDirs();
                if (mediaDirs != null) {
                    for (File dir : mediaDirs) {
                        if (dir != null) removed += cleanDirectoryRecursive(dir);
                    }
                }
            } catch (Exception e) {
                Log.w("x1y2z", "AntiCheat scan warning: " + e.getMessage());
            }

            SharedPreferenceCore sp = new SharedPreferenceCore();
            sp.setBoolean(appContext, "AIM", false);
            sp.setBoolean(appContext, "MODIFIED_DATA", false);
            sp.setBoolean(appContext, "AML", false);
            sp.setBoolean(appContext, "CLEO", false);
            sp.setBoolean(appContext, "MLOADER", false);

            long elapsed = System.currentTimeMillis() - start;
            if (elapsed < 900L) {
                try { Thread.sleep(900L - elapsed); } catch (InterruptedException ignored) {}
            }

            final String acMeta = removed > 0
                    ? ("Đã loại bỏ " + removed + " tệp/thư mục không hợp lệ")
                    : "Không phát hiện tệp chỉnh sửa trái phép";

            runOnUiThread(() -> {
                if (isFinishing() || isDestroyed() || mNavigating) return;
                updateLoadingUI("Sẵn sàng vào thành phố", 100, acMeta);
                mUiHandler.postDelayed(() -> navigateTo(MainActivity.class), 650L);
            });
        }).start();
    }

    private int cleanDirectoryRecursive(File dir) {
        if (dir == null || !dir.exists() || !dir.isDirectory()) return 0;
        int count = 0;
        File[] children = dir.listFiles();
        if (children == null) return 0;
        for (File child : children) {
            String lowerName = child.getName().toLowerCase(Locale.US);
            if (child.isDirectory()) {
                if (FORBIDDEN_DIRS.contains(lowerName)) {
                    count += deleteRecursively(child);
                } else {
                    count += cleanDirectoryRecursive(child);
                }
            } else {
                for (String ext : FORBIDDEN_EXTS) {
                    if (lowerName.endsWith(ext)) {
                        if (child.delete()) count++;
                        break;
                    }
                }
            }
        }
        return count;
    }

    private int deleteRecursively(File file) {
        if (file == null || !file.exists()) return 0;
        int count = 0;
        if (file.isDirectory()) {
            File[] children = file.listFiles();
            if (children != null) {
                for (File child : children) {
                    count += deleteRecursively(child);
                }
            }
        }
        if (file.delete()) count++;
        return count;
    }

    private void bindUpdateService() {
        if (!mIsBind) {
            mIsBind = bindService(new Intent(SplashActivity.this, UpdateService.class), mConnection, Context.BIND_AUTO_CREATE);
        }
    }

    private void navigateTo(Class<?> target) {
        if (mNavigating || isFinishing() || isDestroyed()) return;
        mNavigating = true;
        releaseBgmPlayer();
        releaseVideoPlayer();
        startActivity(new Intent(SplashActivity.this, target));
        finish();
    }

    private void sendToService(int what, Bundle data) {
        if (mService == null) return;
        Message msg = Message.obtain(null, what);
        msg.replyTo = mMessenger;
        if (data != null) msg.setData(data);
        try {
            mService.send(msg);
        } catch (RemoteException e) {
            showErrorPanel(35, "Mất kết nối dịch vụ cập nhật", "Vui lòng bấm Thử lại");
        }
    }

    private void installApkUpdate(String apkPath) {
        try {
            File apk = new File(apkPath);
            if (!apk.exists()) {
                showErrorPanel(85, "Không tìm thấy tệp cập nhật", "Vui lòng bấm Thử lại");
                return;
            }
            Uri uri = FileProvider.getUriForFile(this, getPackageName() + ".provider", apk);
            Intent intent = new Intent(Intent.ACTION_VIEW);
            intent.setDataAndType(uri, "application/vnd.android.package-archive");
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK);
            startActivity(intent);
        } catch (Exception e) {
            showErrorPanel(85, "Không thể mở trình cài đặt", "Kiểm tra quyền cài ứng dụng rồi bấm Thử lại");
        }
    }

    public class IncomingHandler extends Handler {
        public IncomingHandler(Looper looper) {
            super(looper);
        }

        @Override
        public void handleMessage(@NonNull Message msg) {
            super.handleMessage(msg);
            if (mNavigating || isFinishing() || isDestroyed()) return;

            Bundle data = msg.getData();
            if (msg.what == 4) {
                String statusStr = data.getString("status", "");
                if (statusStr.isEmpty()) return;
                boolean withProgress = data.getBoolean("withProgress", false);

                if (withProgress && "DownloadGameData".equals(statusStr)) {
                    mIsDownloadingData = true;
                    long current = data.getLong("current", 0L);
                    long total = Math.max(1L, data.getLong("total", 1L));
                    long currentFile = data.getLong("currentfile", 0L) + 1;
                    long totalFiles = Math.max(1L, data.getLong("totalfiles", 1L));
                    String fileName = data.getString("filename", "");

                    int rawPct = (int) Math.min(100, (current * 100L) / total);
                    int uiPct = 40 + (int) (rawPct * 0.48f);
                    String meta = String.format(Locale.US,
                            "Tệp %d/%d • %.1f / %.1f MB • %s",
                            currentFile, totalFiles,
                            current / (1024.0 * 1024.0),
                            total / (1024.0 * 1024.0),
                            fileName);
                    updateLoadingUI("Đang tải dữ liệu trò chơi...", uiPct, meta);
                    return;
                }

                if (withProgress && "DownloadGame".equals(statusStr)) {
                    mIsDownloadingData = true;
                    long current = data.getLong("current", 0L);
                    long total = Math.max(1L, data.getLong("total", 1L));
                    int rawPct = (int) Math.min(100, (current * 100L) / total);
                    updateLoadingUI("Đang tải bản cập nhật Launcher...",
                            40 + (int) (rawPct * 0.48f),
                            String.format(Locale.US, "%.1f / %.1f MB",
                                    current / (1024.0 * 1024.0),
                                    total / (1024.0 * 1024.0)));
                    return;
                }

                UpdateActivity.UpdateStatus valueOf = UpdateActivity.UpdateStatus.valueOf(statusStr);
                if (valueOf == UpdateActivity.UpdateStatus.Undefined) {
                    sendToService(5, null);
                } else if (valueOf == UpdateActivity.UpdateStatus.CheckUpdate) {
                    updateLoadingUI("Đang đối chiếu dữ liệu...", 38, "Kiểm tra phiên bản & tệp tài nguyên");
                }
            } else if (msg.what == 5) {
                String statusStr = data.getString("status", "");
                if (statusStr.isEmpty()) return;
                UpdateActivity.GameStatus gameStatus = UpdateActivity.GameStatus.valueOf(statusStr);

                if (gameStatus == UpdateActivity.GameStatus.UpdateRequired) {
                    mIsDownloadingData = true;
                    updateLoadingUI("Đang chuẩn bị tải dữ liệu...", 40, "Đồng bộ tệp gốc từ máy chủ");
                    sendToService(1, null);
                } else if (gameStatus == UpdateActivity.GameStatus.GameUpdateRequired) {
                    mIsDownloadingData = true;
                    updateLoadingUI("Phát hiện phiên bản mới...", 40, "Đang tải bản cập nhật...");
                    sendToService(2, null);
                } else if (gameStatus == UpdateActivity.GameStatus.Unknown) {
                    showErrorPanel(38, "Không thể kết nối máy chủ cập nhật",
                            "Kiểm tra mạng hoặc thử lại sau ít phút");
                } else {
                    mIsDownloadingData = false;
                    runAntiCheatAndGoHome();
                }
            } else if (msg.what == 1) {
                mIsDownloadingData = false;
                runAntiCheatAndGoHome();
            } else if (msg.what == 2) {
                mIsDownloadingData = false;
                installApkUpdate(data.getString("apkPath", ""));
            }
        }
    }

    public void checkUpdate() {
        Bundle b = new Bundle();
        b.putInt("gputype", mGpuType);
        sendToService(0, b);
    }

    public boolean isPermissionsGranted() {
        for (String permission : permissions) {
            if (ContextCompat.checkSelfPermission(this, permission) != PackageManager.PERMISSION_GRANTED) {
                return false;
            }
        }
        return true;
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, @NonNull String[] permissions, @NonNull int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode != 1) return;
        if (!isPermissionsGranted()) {
            Toast.makeText(this, "Vui lòng cấp quyền để sử dụng đầy đủ tính năng (ghi âm/bộ nhớ)!", Toast.LENGTH_LONG).show();
        }
        connectOrCheckUpdate();
    }

    @Override
    public void onBackPressed() {
        if (mIsDownloadingData) {
            new AlertDialog.Builder(this)
                    .setTitle("Thoát khi đang tải?")
                    .setMessage("Các tệp đã tải xong sẽ được giữ lại. Lần mở sau sẽ tiếp tục tải phần còn thiếu.")
                    .setPositiveButton("Thoát", (d, w) -> {
                        finishAndRemoveTask();
                        System.exit(0);
                    })
                    .setNegativeButton("Tiếp tục tải", null)
                    .show();
        } else {
            super.onBackPressed();
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        if (mBgmPlayer != null && mBgmPlayer.isPlaying()) mBgmPlayer.pause();
        if (mVinylAnimator != null && mVinylAnimator.isStarted()) mVinylAnimator.pause();
        if (mVideoPlayer != null && mVideoPlayer.isPlaying()) mVideoPlayer.pause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (prefs == null) prefs = getSharedPreferences(getPackageName(), MODE_PRIVATE);
        SharedPreferenceCore sp = new SharedPreferenceCore();
        if (prefs.getBoolean("firstrun", true)) {
            sp.setInt(getApplicationContext(), "FPS_LIMIT", 60);
            sp.setInt(getApplicationContext(), "MESSAGE_COUNT", 6);
            sp.setInt(getApplicationContext(), "VERSION", 0);
            prefs.edit().putBoolean("firstrun", false).commit();
        }
        sp.setBoolean(getApplicationContext(), "AIM", false);
        sp.setBoolean(getApplicationContext(), "MODIFIED_DATA", false);
        sp.setBoolean(getApplicationContext(), "AML", false);
        sp.setBoolean(getApplicationContext(), "CLEO", false);
        sp.setBoolean(getApplicationContext(), "MLOADER", false);

        if (mVideoPlayer != null && !mVideoPlayer.isPlaying() && !mNavigating) {
            try { mVideoPlayer.start(); } catch (Exception ignored) {}
        }
        if (!mNavigating && (mVideoHasAudio || mBgmResId != 0)) {
            mBgmMuted = sp.getBoolean(getApplicationContext(), PREF_BGM_MUTED);
            applyAudioState();
        }
    }

    @Override
    public void onDestroy() {
        mUiHandler.removeCallbacksAndMessages(null);
        releaseBgmPlayer();
        releaseVideoPlayer();
        super.onDestroy();
        if (mIsBind) {
            try { unbindService(mConnection); } catch (Exception ignored) {}
            mIsBind = false;
        }
    }
}