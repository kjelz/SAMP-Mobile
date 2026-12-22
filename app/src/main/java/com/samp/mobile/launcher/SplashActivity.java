package com.samp.mobile.launcher;

import android.content.ComponentName;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.opengl.GLSurfaceView;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;
import android.util.Log;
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

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

@Obfuscate
public class SplashActivity extends AppCompatActivity {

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

    private final ServiceConnection mConnection = new ServiceConnection() {
        public void onServiceConnected(ComponentName componentName, IBinder iBinder) {
            mService = new Messenger(iBinder);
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

        if (!Util.isNetworkConnected(Config.currentContext)) {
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

                runOnUiThread(new Runnable() {
                    @Override
                    public void run() {
                        if (isFinishing() || isDestroyed()) {
                            return;
                        }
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
                    if (!new SharedPreferenceCore().getBoolean(SplashActivity.this, "MODIFIED_DATA")) {
                        if (!mDialogShown && !isFinishing() && !isDestroyed()) {
                            mDialogShown = true;
                            mActiveDialog = builder.setTitle("Cập nhật dữ liệu game")
                                    .setMessage("Phát hiện bản cập nhật dữ liệu mới cho ViceRP-VN.\nBạn có muốn tải ngay không?")
                                    .setCancelable(false)
                                    .setPositiveButton("Tải ngay", new DialogInterface.OnClickListener() {
                                        public void onClick(DialogInterface dialog, int id) {
                                            dialog.dismiss();
                                            navigateTo(UpdateActivity.class, UpdateActivity.UpdateMode.GameDataUpdate.name());
                                        }
                                    })
                                    .setNegativeButton("Để sau", new DialogInterface.OnClickListener() {
                                        @Override
                                        public void onClick(DialogInterface dialog, int i) {
                                            dialog.dismiss();
                                            navigateTo(MainActivity.class, null);
                                        }
                                    })
                                    .create();
                            mActiveDialog.show();
                        }
                    } else {
                        navigateTo(MainActivity.class, null);
                    }
                } else if (valueOf2 == UpdateActivity.GameStatus.GameUpdateRequired) {
                    navigateTo(UpdateActivity.class, UpdateActivity.UpdateMode.GameUpdate.name());
                } else {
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
    public void onDestroy() {
        dismissActiveDialog();
        super.onDestroy();
        if (mIsBind) {
            unbindService(mConnection);
            mIsBind = false;
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (prefs == null) {
            prefs = getSharedPreferences(getPackageName(), MODE_PRIVATE);
        }
        if (prefs.getBoolean("firstrun", true)) {
            new SharedPreferenceCore().setInt(getApplicationContext(), "FPS_LIMIT", 60);
            new SharedPreferenceCore().setInt(getApplicationContext(), "MESSAGE_COUNT", 6);
            new SharedPreferenceCore().setBoolean(getApplicationContext(), "AIM", false);
            new SharedPreferenceCore().setBoolean(getApplicationContext(), "MODIFIED_DATA", false);
            new SharedPreferenceCore().setBoolean(getApplicationContext(), "AML", false);
            new SharedPreferenceCore().setBoolean(getApplicationContext(), "CLEO", false);
            new SharedPreferenceCore().setBoolean(getApplicationContext(), "MLOADER", false);
            new SharedPreferenceCore().setInt(getApplicationContext(), "VERSION", 0);
            prefs.edit().putBoolean("firstrun", false).commit();
        }
    }
}