package com.samp.mobile.launcher;

import android.animation.ObjectAnimator;
import android.content.ComponentName;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Matrix;
import android.graphics.SurfaceTexture;
import android.media.MediaPlayer;
import android.net.Uri;
import android.opengl.GLSurfaceView;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;
import android.util.Log;
import android.view.Surface;
import android.view.TextureView;
import android.view.View;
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
    AlertDialog.Builder builder;
    private AlertDialog mActiveDialog;

    private boolean mGpuChecked = false;
    private boolean mDialogShown = false;
    private boolean mNavigating = false;

    // UI Loading
    private TextView mStatusText;
    private TextView mPercentText;
    private ProgressBar mProgressBar;
    private TextView mMetaText;

    // Video nền MP4
    private TextureView mVideoView;
    private MediaPlayer mVideoPlayer;
    private Surface mVideoSurface;
    private int mVideoResId = 0;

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
            updateLoadingUI("Đang kiểm tra cập nhật dữ liệu...", 72, "Đồng bộ tệp chuẩn từ máy chủ");
            checkUpdate();
        }

        public void onServiceDisconnected(ComponentName componentName) {
            mService = null;
        }
    };

    public IncomingHandler mInHandler;
    public Messenger mMessenger;
    public Messenger mService;

    private boolean mIsBind;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_splash);

        Config.currentContext = this;
        prefs = getSharedPreferences(getPackageName(), MODE_PRIVATE);
        builder = new AlertDialog.Builder(this);

        mStatusText = findViewById(R.id.splash_status);
        mPercentText = findViewById(R.id.splash_percent);
        mProgressBar = findViewById(R.id.splash_progress);
        mMetaText = findViewById(R.id.splash_meta);
        mVideoView = findViewById(R.id.splash_video);
        mVinylView = findViewById(R.id.splash_vinyl);
        mMusicStateText = findViewById(R.id.splash_music_state);
        mMusicPill = findViewById(R.id.splash_music_pill);

        setupBackgroundVideo();
        setupLoadingMusic();

        // Anti-Cheat: quét và xóa ngầm thư mục/file mod lạ khi mở launcher
        cleanForbiddenModsAsync();

        if (!Util.isNetworkConnected(Config.currentContext)) {
            updateLoadingUI("Không có kết nối mạng", 0, "Vui lòng kiểm tra Wi-Fi hoặc 4G");
            mActiveDialog = builder.setTitle("Không có kết nối mạng")
                    .setMessage("Vui lòng bật Wi-Fi hoặc dữ liệu di động rồi mở lại launcher.")
                    .setCancelable(false)
                    .setPositiveButton("Thoát", new DialogInterface.OnClickListener() {
                        public void onClick(DialogInterface dialog, int id) {
                            dialog.dismiss();
                            FirebaseCrashlytics.getInstance().setCrashlyticsCollectionEnabled(false);
                            finishAndRemoveTask();
                            System.exit(0);
                        }
                    })
                    .show();
            return;
        }

        mInHandler = new IncomingHandler();
        mMessenger = new Messenger(mInHandler);

        updateLoadingUI("Đang kiểm tra phần cứng đồ họa...", 28, "Phát hiện định dạng texture GPU");

        GLSurfaceView.Renderer mGlRenderer = new GLSurfaceView.Renderer() {
            @Override
            public void onSurfaceCreated(GL10 gl10, EGLConfig eglConfig) {
                if (mGpuChecked) {
                    return;
                }
                mGpuChecked = true;

                UpdateActivity.eGPUType egputype;
                String glGetString = gl10.glGetString(GL10.GL_EXTENSIONS);
                if (glGetString == null) {
                    glGetString = "";
                }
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
                Log.e("x1y2z", "GPU name: " + glGetString);
                Log.e("x1y2z", "GPU type: " + egputype.name());
                new SharedPreferenceCore().setString(getApplicationContext(), "GPU_TYPE", egputype.name());

                final String gpuLabel = egputype.name();
                runOnUiThread(new Runnable() {
                    @Override
                    public void run() {
                        if (isFinishing() || isDestroyed()) {
                            return;
                        }
                        updateLoadingUI("Đang kết nối máy chủ dữ liệu...", 54, "Đồ họa: " + gpuLabel + " • Bảo mật tệp gốc");
                        if (isPermissionsGranted()) {
                            bindUpdateService();
                        } else {
                            ActivityCompat.requestPermissions(SplashActivity.this, permissions, 1);
                        }
                    }
                });
            }

            @Override
            public void onSurfaceChanged(GL10 gl10, int i, int i1) {
            }

            @Override
            public void onDrawFrame(GL10 gl10) {
            }
        };

        ConstraintLayout gpuLayout = findViewById(R.id.gpu);
        GLSurfaceView mGlSurfaceView = new GLSurfaceView(this);
        mGlSurfaceView.setEGLContextClientVersion(2);
        mGlSurfaceView.setRenderer(mGlRenderer);
        gpuLayout.addView(mGlSurfaceView);
    }

    private void updateLoadingUI(String status, int percent, String meta) {
        if (mStatusText != null && status != null) {
            mStatusText.setText(status);
        }
        if (mPercentText != null) {
            mPercentText.setText(percent + "%");
        }
        if (mProgressBar != null) {
            mProgressBar.setProgress(percent);
        }
        if (mMetaText != null && meta != null) {
            mMetaText.setText(meta);
        }
    }

    // ==================== VIDEO NỀN MP4 ====================
    private void setupBackgroundVideo() {
        mVideoResId = getResources().getIdentifier("bg_loading", "raw", getPackageName());
        if (mVideoView == null || mVideoResId == 0) {
            if (mVideoView != null) {
                mVideoView.setVisibility(View.GONE);
            }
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
            public void onSurfaceTextureUpdated(@NonNull SurfaceTexture surfaceTexture) {
            }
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
            mVideoPlayer.setVolume(0f, 0f);
            mVideoPlayer.setOnPreparedListener(new MediaPlayer.OnPreparedListener() {
                @Override
                public void onPrepared(MediaPlayer mp) {
                    if (isFinishing() || isDestroyed()) {
                        releaseVideoPlayer();
                        return;
                    }
                    applyVideoCenterCrop(viewWidth, viewHeight, mp.getVideoWidth(), mp.getVideoHeight());
                    mp.start();
                }
            });
            mVideoPlayer.prepareAsync();
        } catch (Exception e) {
            Log.w("x1y2z", "Video bg warning: " + e.getMessage());
            releaseVideoPlayer();
        }
    }

    private void applyVideoCenterCrop(int viewWidth, int viewHeight, int videoWidth, int videoHeight) {
        if (mVideoView == null || viewWidth <= 0 || viewHeight <= 0 || videoWidth <= 0 || videoHeight <= 0) {
            return;
        }
        float scaleX = (float) viewWidth / videoWidth;
        float scaleY = (float) viewHeight / videoHeight;
        float maxScale = Math.max(scaleX, scaleY);
        float scaledW = videoWidth * maxScale;
        float scaledH = videoHeight * maxScale;
        float dx = (viewWidth - scaledW) / 2f;
        float dy = (viewHeight - scaledH) / 2f;

        Matrix matrix = new Matrix();
        matrix.setScale(scaledW / viewWidth, scaledH / viewHeight);
        matrix.postTranslate(dx, dy);
        mVideoView.setTransform(matrix);
    }

    private void releaseVideoPlayer() {
        if (mVideoPlayer != null) {
            try {
                if (mVideoPlayer.isPlaying()) {
                    mVideoPlayer.stop();
                }
                mVideoPlayer.release();
            } catch (Exception ignored) {
            }
            mVideoPlayer = null;
        }
        if (mVideoSurface != null) {
            mVideoSurface.release();
            mVideoSurface = null;
        }
    }

    // ==================== NHẠC NỀN + ĐĨA QUAY ====================
    private void setupLoadingMusic() {
        mBgmResId = getResources().getIdentifier("bgm_loading", "raw", getPackageName());
        if (mMusicPill == null) {
            return;
        }
        if (mBgmResId == 0) {
            mMusicPill.setVisibility(View.GONE);
            return;
        }

        if (mVinylView != null) {
            mVinylAnimator = ObjectAnimator.ofFloat(mVinylView, "rotation", 0f, 360f);
            mVinylAnimator.setDuration(6000);
            mVinylAnimator.setRepeatCount(ObjectAnimator.INFINITE);
            mVinylAnimator.setInterpolator(new LinearInterpolator());
        }

        mBgmMuted = new SharedPreferenceCore().getBoolean(getApplicationContext(), PREF_BGM_MUTED);
        try {
            mBgmPlayer = MediaPlayer.create(this, mBgmResId);
            if (mBgmPlayer != null) {
                mBgmPlayer.setLooping(true);
                mBgmPlayer.setVolume(0.75f, 0.75f);
            }
        } catch (Exception e) {
            Log.w("x1y2z", "BGM loading warning: " + e.getMessage());
        }

        applyBgmState();

        mMusicPill.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                mBgmMuted = !mBgmMuted;
                new SharedPreferenceCore().setBoolean(getApplicationContext(), PREF_BGM_MUTED, mBgmMuted);
                applyBgmState();
            }
        });
    }

    private void applyBgmState() {
        if (mBgmMuted) {
            if (mBgmPlayer != null && mBgmPlayer.isPlaying()) {
                mBgmPlayer.pause();
            }
            if (mVinylAnimator != null && mVinylAnimator.isStarted()) {
                mVinylAnimator.pause();
            }
            if (mMusicStateText != null) {
                mMusicStateText.setText("Đã tắt • Chạm để bật");
            }
        } else {
            if (mBgmPlayer != null && !mBgmPlayer.isPlaying()) {
                try {
                    mBgmPlayer.start();
                } catch (Exception ignored) {
                }
            }
            if (mVinylAnimator != null) {
                if (!mVinylAnimator.isStarted()) {
                    mVinylAnimator.start();
                } else {
                    mVinylAnimator.resume();
                }
            }
            if (mMusicStateText != null) {
                mMusicStateText.setText("Đang phát • Chạm để tắt");
            }
        }
    }

    private void releaseBgmPlayer() {
        if (mVinylAnimator != null) {
            mVinylAnimator.cancel();
            mVinylAnimator = null;
        }
        if (mBgmPlayer != null) {
            try {
                if (mBgmPlayer.isPlaying()) {
                    mBgmPlayer.stop();
                }
                mBgmPlayer.release();
            } catch (Exception ignored) {
            }
            mBgmPlayer = null;
        }
    }

    // ==================== ANTI-CHEAT ====================
    private void cleanForbiddenModsAsync() {
        final Context appContext = getApplicationContext();
        new Thread(new Runnable() {
            @Override
            public void run() {
                try {
                    File extFiles = appContext.getExternalFilesDir(null);
                    if (extFiles != null) {
                        cleanDirectoryRecursive(extFiles);
                    }
                    File[] mediaDirs = appContext.getExternalMediaDirs();
                    if (mediaDirs != null) {
                        for (File dir : mediaDirs) {
                            if (dir != null) {
                                cleanDirectoryRecursive(dir);
                            }
                        }
                    }
                } catch (Exception e) {
                    Log.w("x1y2z", "AntiCheat scan warning: " + e.getMessage());
                }
            }
        }).start();
    }

    private void cleanDirectoryRecursive(File dir) {
        if (dir == null || !dir.exists() || !dir.isDirectory()) {
            return;
        }
        File[] children = dir.listFiles();
        if (children == null) {
            return;
        }
        for (File child : children) {
            String lowerName = child.getName().toLowerCase(Locale.US);
            if (child.isDirectory()) {
                if (FORBIDDEN_DIRS.contains(lowerName)) {
                    deleteRecursively(child);
                    Log.i("x1y2z", "AntiCheat removed dir: " + child.getAbsolutePath());
                } else {
                    cleanDirectoryRecursive(child);
                }
            } else {
                for (String ext : FORBIDDEN_EXTS) {
                    if (lowerName.endsWith(ext)) {
                        //noinspection ResultOfMethodCallIgnored
                        child.delete();
                        Log.i("x1y2z", "AntiCheat removed file: " + child.getAbsolutePath());
                        break;
                    }
                }
            }
        }
    }

    private void deleteRecursively(File file) {
        if (file == null || !file.exists()) {
            return;
        }
        if (file.isDirectory()) {
            File[] children = file.listFiles();
            if (children != null) {
                for (File child : children) {
                    deleteRecursively(child);
                }
            }
        }
        //noinspection ResultOfMethodCallIgnored
        file.delete();
    }

    private void bindUpdateService() {
        if (!mIsBind) {
            mIsBind = bindService(new Intent(SplashActivity.this, UpdateService.class), mConnection, Context.BIND_AUTO_CREATE);
        }
    }

    private void dismissActiveDialog() {
        if (mActiveDialog != null && mActiveDialog.isShowing()) {
            mActiveDialog.dismiss();
        }
        mActiveDialog = null;
    }

    private void navigateTo(Class<?> target, String updateMode) {
        if (mNavigating || isFinishing() || isDestroyed()) {
            return;
        }
        mNavigating = true;
        dismissActiveDialog();
        releaseBgmPlayer();
        releaseVideoPlayer();
        Intent intent = new Intent(SplashActivity.this, target);
        if (updateMode != null) {
            intent.putExtra("mode", updateMode);
        }
        startActivity(intent);
        finish();
    }

    public class IncomingHandler extends Handler {
        public IncomingHandler() {
        }

        @Override
        public void handleMessage(@NonNull Message msg) {
            super.handleMessage(msg);
            if (mNavigating || isFinishing() || isDestroyed()) {
                return;
            }
            if (msg.what == 4) {
                String statusStr = msg.getData().getString("status", "");
                if (statusStr.isEmpty()) return;
                UpdateActivity.UpdateStatus valueOf = UpdateActivity.UpdateStatus.valueOf(statusStr);
                if (valueOf == UpdateActivity.UpdateStatus.Undefined) {
                    if (mService != null) {
                        Message obtain = Message.obtain((Handler) null, 5);
                        obtain.replyTo = mMessenger;
                        try {
                            mService.send(obtain);
                        } catch (RemoteException e5) {
                            e5.printStackTrace();
                        }
                    }
                } else if (valueOf == UpdateActivity.UpdateStatus.CheckUpdate) {
                    updateLoadingUI("Đang đối chiếu dữ liệu...", 84, "Kiểm tra phiên bản & tệp tài nguyên");
                    if (mService != null) {
                        Message obtain2 = Message.obtain((Handler) null, 4);
                        obtain2.replyTo = mMessenger;
                        try {
                            mService.send(obtain2);
                        } catch (RemoteException e6) {
                            e6.printStackTrace();
                        }
                    }
                }
            } else if (msg.what == 5) {
                String statusStr = msg.getData().getString("status", "");
                if (statusStr.isEmpty()) return;
                UpdateActivity.GameStatus valueOf2 = UpdateActivity.GameStatus.valueOf(statusStr);
                Log.i("x1y2z", "gameStatus = " + valueOf2);

                if (valueOf2 == UpdateActivity.GameStatus.UpdateRequired) {
                    updateLoadingUI("Cần đồng bộ dữ liệu game", 90, "Phát hiện tệp thiếu hoặc chưa đúng bản gốc");
                    if (!mDialogShown && !isFinishing() && !isDestroyed()) {
                        mDialogShown = true;
                        mActiveDialog = builder.setTitle("Cập nhật dữ liệu game")
                                .setMessage("Dữ liệu ViceRP-VN cần được cập nhật hoặc đồng bộ lại tệp gốc.\nNhấn Tải ngay để tiếp tục.")
                                .setCancelable(false)
                                .setPositiveButton("Tải ngay", new DialogInterface.OnClickListener() {
                                    public void onClick(DialogInterface dialog, int id) {
                                        dialog.dismiss();
                                        navigateTo(UpdateActivity.class, UpdateActivity.UpdateMode.GameDataUpdate.name());
                                    }
                                })
                                .create();
                        mActiveDialog.show();
                    }
                } else if (valueOf2 == UpdateActivity.GameStatus.GameUpdateRequired) {
                    updateLoadingUI("Có phiên bản mới", 95, "Chuyển sang trình cập nhật...");
                    navigateTo(UpdateActivity.class, UpdateActivity.UpdateMode.GameUpdate.name());
                } else {
                    updateLoadingUI("Sẵn sàng vào thành phố", 100, "Đang mở sảnh ViceRP-VN...");
                    navigateTo(MainActivity.class, null);
                }
            }
        }
    }

    public void checkUpdate() {
        Log.d("x1y2z", "checkUpdate");
        if (mService == null) {
            return;
        }
        Message obtain = Message.obtain((Handler) null, 0);
        obtain.getData().putInt("gputype", mGpuType);
        obtain.replyTo = mMessenger;
        try {
            mService.send(obtain);
        } catch (RemoteException e5) {
            e5.printStackTrace();
        }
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
        if (requestCode != 1) {
            return;
        }
        if (isPermissionsGranted()) {
            bindUpdateService();
        } else {
            Toast.makeText(this, "Vui lòng cấp quyền để sử dụng đầy đủ tính năng (ghi âm/bộ nhớ)!", Toast.LENGTH_LONG).show();
            bindUpdateService();
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        if (mBgmPlayer != null && mBgmPlayer.isPlaying()) {
            mBgmPlayer.pause();
        }
        if (mVinylAnimator != null && mVinylAnimator.isStarted()) {
            mVinylAnimator.pause();
        }
        if (mVideoPlayer != null && mVideoPlayer.isPlaying()) {
            mVideoPlayer.pause();
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (prefs == null) {
            prefs = getSharedPreferences(getPackageName(), MODE_PRIVATE);
        }
        SharedPreferenceCore sp = new SharedPreferenceCore();
        if (prefs.getBoolean("firstrun", true)) {
            sp.setInt(getApplicationContext(), "FPS_LIMIT", 60);
            sp.setInt(getApplicationContext(), "MESSAGE_COUNT", 6);
            sp.setInt(getApplicationContext(), "VERSION", 0);
            prefs.edit().putBoolean("firstrun", false).commit();
        }
        // Anti-Cheat: luôn ép tắt các cờ mod/cheat ở mỗi lần mở lại app
        sp.setBoolean(getApplicationContext(), "AIM", false);
        sp.setBoolean(getApplicationContext(), "MODIFIED_DATA", false);
        sp.setBoolean(getApplicationContext(), "AML", false);
        sp.setBoolean(getApplicationContext(), "CLEO", false);
        sp.setBoolean(getApplicationContext(), "MLOADER", false);

        if (mVideoPlayer != null && !mVideoPlayer.isPlaying() && !mNavigating) {
            try {
                mVideoPlayer.start();
            } catch (Exception ignored) {
            }
        }
        if (!mNavigating && mBgmResId != 0) {
            mBgmMuted = sp.getBoolean(getApplicationContext(), PREF_BGM_MUTED);
            applyBgmState();
        }
    }

    @Override
    public void onDestroy() {
        dismissActiveDialog();
        releaseBgmPlayer();
        releaseVideoPlayer();
        super.onDestroy();
        if (mIsBind) {
            unbindService(mConnection);
            mIsBind = false;
        }
    }
}