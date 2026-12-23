package com.samp.mobile.launcher;

import android.app.Service;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.IBinder;
import android.os.Looper;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;
import android.util.Log;

import com.android.volley.Response;
import com.android.volley.VolleyError;
import com.android.volley.toolbox.StringRequest;
import com.android.volley.toolbox.Volley;
import com.downloader.Error;
import com.downloader.OnDownloadListener;
import com.downloader.OnProgressListener;
import com.downloader.PRDownloader;
import com.downloader.PRDownloaderConfig;
import com.downloader.Progress;
import com.joom.paranoid.Obfuscate;
import com.samp.mobile.launcher.config.Config;
import com.samp.mobile.launcher.data.FilesData;
import com.samp.mobile.launcher.util.SharedPreferenceCore;
import com.samp.mobile.launcher.util.Util;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.MalformedURLException;
import java.net.URL;
import java.util.ArrayList;

@Obfuscate
public class UpdateService extends Service {

    private static final int MAX_FILE_RETRIES = 3;

    Messenger mMessenger;
    Messenger mActivityMessenger;
    IncomingHandler mInHandler;

    public UpdateActivity.GameStatus mGameStatus = UpdateActivity.GameStatus.Unknown;
    public UpdateActivity.UpdateStatus mUpdateStatus = UpdateActivity.UpdateStatus.Undefined;

    public boolean mDownloadingStatus = false;
    private boolean mLastDownloadFailed = false;

    public long mUpdateGameDataSize = 0;
    public long mUpdateGameDataSizeUpdated = 0;
    public String mUpdateGameURL = "";
    public int mUpdateVersion;

    public ArrayList<String> mUpdateFiles = new ArrayList<>();
    public ArrayList<String> mUpdateFilesName = new ArrayList<>();
    public ArrayList<Long> mUpdateFilesSize = new ArrayList<>();
    public ArrayList<String> mUpdateFilesUrl = new ArrayList<>();

    public int mGpuType = 0;

    @Override
    public void onCreate() {
        super.onCreate();
        HandlerThread handlerThread = new HandlerThread("ServiceStartArguments", 10);
        handlerThread.start();
        PRDownloader.initialize(getApplicationContext(), PRDownloaderConfig.newBuilder()
                .setDatabaseEnabled(true)
                .setReadTimeout(30000)
                .setConnectTimeout(30000)
                .build());
        mInHandler = new IncomingHandler(handlerThread.getLooper());
        mMessenger = new Messenger(mInHandler);
    }

    @Override
    public IBinder onBind(Intent intent) {
        return mMessenger.getBinder();
    }

    class IncomingHandler extends Handler {
        public IncomingHandler(Looper looper) {
            super(looper);
        }

        @Override
        public void handleMessage(Message msg) {
            mActivityMessenger = msg.replyTo;
            Message obtain;
            if (msg.what == 0) {
                mGpuType = msg.getData().getInt("gputype");
                if (mGpuType == 0) {
                    Log.e("x1y2z", "GPU not found");
                    return;
                }
                startUpdating();
            } else if (msg.what == 1) {
                startGameUpdateChecking();
            } else if (msg.what == 2) {
                updateGame();
            } else if (msg.what == 4) {
                obtain = Message.obtain(mInHandler, 4);
                obtain.getData().putString("status", mUpdateStatus.name());
                obtain.replyTo = mMessenger;
                if (mActivityMessenger != null) {
                    try {
                        mActivityMessenger.send(obtain);
                    } catch (RemoteException e5) {
                        e5.printStackTrace();
                    }
                }
            } else if (msg.what == 5) {
                obtain = Message.obtain(mInHandler, 5);
                obtain.getData().putString("status", mGameStatus.name());
                obtain.replyTo = mMessenger;
                if (mActivityMessenger != null) {
                    try {
                        mActivityMessenger.send(obtain);
                    } catch (RemoteException e5) {
                        e5.printStackTrace();
                    }
                }
            } else if (msg.what == 7) {
                mGpuType = msg.getData().getInt("gputype");
                if (mGpuType == 0) {
                    Log.e("x1y2z", "GPU not found");
                    return;
                }
                startUpdating();
            }
        }
    }

    void startUpdating() {
        setUpdateStatus(UpdateActivity.UpdateStatus.CheckUpdate);
        Volley.newRequestQueue(getApplicationContext()).add(new StringRequest(Config.R2_CLIENT_CONFIG_URL, new Response.Listener<String>() {
            @Override
            public void onResponse(String response) {
                try {
                    mUpdateFiles = new ArrayList<>();
                    mUpdateFilesName = new ArrayList<>();
                    mUpdateFilesSize = new ArrayList<>();
                    mUpdateFilesUrl = new ArrayList<>();
                    mUpdateGameDataSize = 0;

                    JSONObject jSONObject = new JSONObject(response).getJSONObject("client_config");
                    mUpdateVersion = jSONObject.getInt("version_code");
                    mUpdateGameURL = jSONObject.getString("url_launcher");

                    String string = jSONObject.getString("url_cache_files");

                    // Đồng bộ ngầm host/port từ R2 (không log, không hiện UI)
                    String remoteHost = jSONObject.optString("server_host", "").trim();
                    int remotePort = jSONObject.optInt("server_port", 0);
                    String remoteName = jSONObject.optString("server_name", "").trim();
                    if (!remoteHost.isEmpty() && remotePort > 0) {
                        SharedPreferenceCore sp = new SharedPreferenceCore();
                        sp.setString(getApplicationContext(), "REMOTE_HOST", remoteHost);
                        sp.setInt(getApplicationContext(), "REMOTE_PORT", remotePort);
                        if (!remoteName.isEmpty()) {
                            sp.setString(getApplicationContext(), "REMOTE_SERVER_NAME", remoteName);
                        }
                    }

                    getFilesInfo(string);

                    if (!isGameUpdateExists()) {
                        if (mUpdateFiles.isEmpty()) {
                            mGameStatus = UpdateActivity.GameStatus.Updated;
                        } else {
                            mGameStatus = UpdateActivity.GameStatus.UpdateRequired;
                        }
                    } else {
                        mGameStatus = UpdateActivity.GameStatus.GameUpdateRequired;
                    }

                    setUpdateStatus(UpdateActivity.UpdateStatus.Undefined);

                } catch (JSONException e) {
                    e.printStackTrace();
                }
            }
        }, new Response.ErrorListener() {
            @Override
            public void onErrorResponse(VolleyError error) {
                Log.d("x1y2z", "error " + error.toString());
                mGameStatus = UpdateActivity.GameStatus.Unknown;
                Message obtain = Message.obtain(mInHandler, 5);
                obtain.getData().putString("status", mGameStatus.name());
                obtain.replyTo = mMessenger;
                Messenger messenger = mActivityMessenger;
                if (messenger != null) {
                    try {
                        messenger.send(obtain);
                    } catch (RemoteException e5) {
                        e5.printStackTrace();
                    }
                }
            }
        }));
    }

    public void getFilesInfo(String response) throws JSONException {
        Util.responseFilesInt = 0;
        new Thread(new Runnable() {
            @Override
            public void run() {
                HttpURLConnection connection = null;
                BufferedReader reader = null;

                try {
                    URL url = new URL(response);
                    connection = (HttpURLConnection) url.openConnection();
                    connection.connect();

                    InputStream stream = connection.getInputStream();
                    reader = new BufferedReader(new InputStreamReader(stream));

                    StringBuffer buffer = new StringBuffer();
                    String line;

                    while ((line = reader.readLine()) != null) {
                        buffer.append(line).append("\n");
                    }

                    Util.responseFiles = buffer.toString();
                    Util.responseFilesInt = 1;

                } catch (MalformedURLException e) {
                    e.printStackTrace();
                    Util.responseFilesInt = 2;
                } catch (IOException e) {
                    e.printStackTrace();
                    Util.responseFilesInt = 2;
                }
            }
        }).start();
        int i5;
        while (true) {
            i5 = Util.responseFilesInt;
            if (i5 != 0) {
                break;
            }
            try {
                Thread.sleep(30);
            } catch (InterruptedException e) {
                e.printStackTrace();
            }
        }

        if (i5 == 2) return;

        Log.d("x1y2z", "Info: " + Util.responseFiles);
        JSONObject jsonObject = new JSONObject(Util.responseFiles);
        JSONArray jsonArray = jsonObject.getJSONArray("files");
        Log.d("x1y2z", "Length: " + jsonArray.length());
        File baseDir = getExternalFilesDir(null);
        String basePath = (baseDir != null ? baseDir.getAbsolutePath() : "") + "/";

        for (int i = 0; i < jsonArray.length(); i++) {
            JSONObject obj = jsonArray.getJSONObject(i);
            FilesData fileData = new FilesData(
                    obj.getString("name"),
                    obj.getLong("size"),
                    obj.getString("path"),
                    obj.getString("url")
            );
            String name = fileData.getName();
            if (!name.equals("samp_log.txt") && !name.equals("svlog.txt") && !name.equals("gtasatelem.set")
                    && !name.equals("GTASAMP10.b") && !name.equals(".htaccess")
                    && !name.equals("gta_sa.set") && !name.equals("settings.ini")) {

                File file = new File(basePath + fileData.getPath());
                if (!file.exists() || file.length() != fileData.getSize()) {
                    String path = fileData.getPath();
                    if (!path.contains("player") && !path.contains("playerhi") && !path.contains("menu") && !path.contains("samp")) {
                        if (path.contains(".dxt.") && mGpuType != 1)
                            continue;
                        else if (path.contains(".etc.") && mGpuType != 2)
                            continue;
                        else if (path.contains(".pvr.") && mGpuType != 3)
                            continue;
                    }

                    mUpdateFiles.add(path);
                    mUpdateFilesName.add(name);
                    mUpdateFilesSize.add(fileData.getSize());
                    mUpdateFilesUrl.add(fileData.getUrl());
                    mUpdateGameDataSize = mUpdateGameDataSize + fileData.getSize();
                    Log.d("x1y2z", "File queued: " + path + " (" + fileData.getSize() + ")");
                }
            }
        }
    }

    public void updateGame() {
        if (isGameUpdateExists()) {
            Log.d("UpdateService", "updateGame exists");
            downloadGame();
            return;
        }
        Log.d("UpdateService", "updateGame done");
        File file = new File(getExternalFilesDir(null) + "/download/update.apk");
        Message obtain = Message.obtain(mInHandler, 2);
        obtain.getData().putBoolean("status", true);
        obtain.getData().putString("apkPath", file.getAbsolutePath());
        obtain.replyTo = mMessenger;
        if (mActivityMessenger != null) {
            try {
                mActivityMessenger.send(obtain);
            } catch (RemoteException e5) {
                e5.printStackTrace();
            }
        }
    }

    public void startGameUpdateChecking() {
        if (mUpdateFiles != null && !mUpdateFiles.isEmpty()) {
            setUpdateStatus(UpdateActivity.UpdateStatus.DownloadGameData);
            startDataUpdating();
            return;
        }

        Log.d("UpdateService", "updateGameData()");
        Message obtain = Message.obtain(this.mInHandler, 1);
        obtain.getData().putBoolean("status", true);
        obtain.replyTo = mMessenger;
        if (mActivityMessenger != null) {
            try {
                mActivityMessenger.send(obtain);
            } catch (RemoteException e5) {
                e5.printStackTrace();
            }
        }
    }

    public void setUpdateStatus(UpdateActivity.UpdateStatus updateStatus) {
        if (updateStatus.name().length() != 0 && mUpdateStatus != updateStatus) {
            mUpdateStatus = updateStatus;
            Message obtain = Message.obtain(mInHandler, 4);
            obtain.getData().putString("status", mUpdateStatus.name());
            obtain.replyTo = mMessenger;
            Messenger messenger = mActivityMessenger;
            if (messenger != null) {
                try {
                    messenger.send(obtain);
                } catch (RemoteException e5) {
                    e5.printStackTrace();
                }
            }
        }
    }

    private String buildFileUrl(String relPath, String directUrl) {
        if (directUrl != null && !directUrl.isEmpty()) {
            return directUrl;
        }
        String base = Config.R2_FILES_BASE_URL;
        if (!base.endsWith("/")) {
            base = base + "/";
        }
        return base + relPath;
    }

    public void startDataUpdating() {
        ArrayList<String> filesPath = new ArrayList<>(mUpdateFiles);
        ArrayList<String> filesName = new ArrayList<>(mUpdateFilesName);
        ArrayList<Long> filesSize = new ArrayList<>(mUpdateFilesSize);
        ArrayList<String> filesUrl = new ArrayList<>(mUpdateFilesUrl);
        mUpdateFiles.clear();
        mUpdateFilesName.clear();
        mUpdateFilesSize.clear();
        mUpdateFilesUrl.clear();

        int totalCount = filesPath.size();
        Ref.LongRef downloadedTotal = new Ref.LongRef();
        downloadedTotal.element = 0;

        File baseDir = getExternalFilesDir(null);
        String basePath = (baseDir != null ? baseDir.getAbsolutePath() : "") + "/";

        for (int i = 0; i < totalCount; i++) {
            final int index = i;
            final String relPath = filesPath.get(index);
            final String fileName = index < filesName.size() ? filesName.get(index) : new File(relPath).getName();
            final long fileSize = index < filesSize.size() ? filesSize.get(index) : 0L;
            final String url = buildFileUrl(relPath, index < filesUrl.size() ? filesUrl.get(index) : "");

            File file = new File(basePath + relPath);
            File parentDir = file.getParentFile();
            if (parentDir != null && !parentDir.exists()) {
                parentDir.mkdirs();
            }
            String dirPath = parentDir != null ? parentDir.getAbsolutePath() : basePath;

            boolean succeeded = false;
            for (int attempt = 1; attempt <= MAX_FILE_RETRIES; attempt++) {
                if (file.exists()) {
                    file.delete();
                }

                Ref.LongRef lastProgressTime = new Ref.LongRef();
                lastProgressTime.element = System.currentTimeMillis();

                Log.d("x1y2z", "startDataUpdating [" + (index + 1) + "/" + totalCount + "] try " + attempt + ": " + url);

                mDownloadingStatus = true;
                mLastDownloadFailed = false;

                PRDownloader.download(url, dirPath, fileName)
                        .build()
                        .setOnStartOrResumeListener(null)
                        .setOnPauseListener(null)
                        .setOnCancelListener(null)
                        .setOnProgressListener(new OnProgressListener() {
                            @Override
                            public void onProgress(Progress progress) {
                                mDownloadingStatus = true;
                                if (System.currentTimeMillis() - lastProgressTime.element > 100) {
                                    lastProgressTime.element = System.currentTimeMillis();
                                    Message obtain = Message.obtain(mInHandler, 4);
                                    obtain.getData().putString("status", UpdateActivity.UpdateStatus.DownloadGameData.name());
                                    obtain.getData().putBoolean("withProgress", true);
                                    obtain.getData().putLong("current", downloadedTotal.element + progress.currentBytes);
                                    obtain.getData().putLong("total", mUpdateGameDataSize);
                                    obtain.getData().putString("filename", fileName);
                                    obtain.getData().putLong("totalfiles", totalCount);
                                    obtain.getData().putLong("currentfile", index);
                                    if (mActivityMessenger != null) {
                                        try {
                                            mActivityMessenger.send(obtain);
                                        } catch (RemoteException e) {
                                            e.printStackTrace();
                                        }
                                    }
                                }
                            }
                        }).start(new OnDownloadListener() {
                            @Override
                            public void onDownloadComplete() {
                                downloadedTotal.element += fileSize;
                                mLastDownloadFailed = false;
                                mDownloadingStatus = false;
                                Log.d("x1y2z", "completed: " + relPath);
                            }

                            @Override
                            public void onError(Error error) {
                                mLastDownloadFailed = true;
                                mDownloadingStatus = false;
                                Log.e("x1y2z", "error downloadgamedata url=" + url
                                        + " serverErr=" + error.isServerError()
                                        + " connErr=" + error.isConnectionError()
                                        + " code=" + error.getResponseCode()
                                        + " msg=" + error.getServerErrorMessage());
                            }
                        });

                do {
                    try {
                        Thread.sleep(30);
                    } catch (InterruptedException e) {
                        e.printStackTrace();
                    }
                } while (mDownloadingStatus);

                if (!mLastDownloadFailed) {
                    succeeded = true;
                    break;
                }

                try {
                    Thread.sleep(500);
                } catch (InterruptedException e) {
                    e.printStackTrace();
                }
            }

            if (!succeeded) {
                Log.e("x1y2z", "FAILED after " + MAX_FILE_RETRIES + " retries: " + relPath);
            }
        }

        mDownloadingStatus = false;

        Log.d("UpdateService", "updateGameData()");
        Message obtain = Message.obtain(this.mInHandler, 1);
        obtain.getData().putBoolean("status", true);
        obtain.replyTo = mMessenger;
        if (mActivityMessenger != null) {
            try {
                mActivityMessenger.send(obtain);
            } catch (RemoteException e5) {
                e5.printStackTrace();
            }
        }
    }

    public void downloadGame() {
        Log.d("UpdateService", "downloadGame");
        mDownloadingStatus = true;

        File file = new File(getExternalFilesDir(null) + "/download/update.apk");
        if (file.getParentFile() != null && !file.getParentFile().exists()) {
            file.getParentFile().mkdirs();
        }
        if (file.exists()) {
            file.delete();
        }

        Ref.LongRef longRef = new Ref.LongRef();
        longRef.element = System.currentTimeMillis();

        mDownloadingStatus = true;
        PRDownloader.download(mUpdateGameURL, getExternalFilesDir(null) + "/download", "update.apk")
                .build()
                .setOnStartOrResumeListener(null)
                .setOnPauseListener(null)
                .setOnCancelListener(null)
                .setOnProgressListener(new OnProgressListener() {
                    @Override
                    public void onProgress(Progress progress) {
                        mDownloadingStatus = true;
                        if (System.currentTimeMillis() - longRef.element > 100) {
                            longRef.element = System.currentTimeMillis();
                            Message obtain = Message.obtain(mInHandler, 4);
                            obtain.getData().putString("status", UpdateActivity.UpdateStatus.DownloadGame.name());
                            obtain.getData().putBoolean("withProgress", true);
                            obtain.getData().putLong("current", progress.currentBytes);
                            obtain.getData().putLong("total", progress.totalBytes);
                            obtain.getData().putString("filename", "update.apk");
                            obtain.getData().putLong("totalfiles", 1);
                            obtain.getData().putLong("currentfile", 1);
                            if (mActivityMessenger != null) {
                                try {
                                    mActivityMessenger.send(obtain);
                                } catch (RemoteException e) {
                                    e.printStackTrace();
                                }
                            }
                        }
                    }
                }).start(new OnDownloadListener() {
                    @Override
                    public void onDownloadComplete() {
                        Message obtain = Message.obtain(UpdateService.this.mInHandler, 2);
                        obtain.getData().putBoolean("status", true);
                        obtain.getData().putString("apkPath", file.getAbsolutePath());
                        obtain.replyTo = mMessenger;
                        if (mActivityMessenger != null) {
                            try {
                                mActivityMessenger.send(obtain);
                            } catch (RemoteException e5) {
                                e5.printStackTrace();
                            }
                        }
                        setUpdateStatus(UpdateActivity.UpdateStatus.Undefined);
                        mDownloadingStatus = false;
                        Log.d("x1y2z", "completed");
                    }

                    @Override
                    public void onError(Error error) {
                        mDownloadingStatus = false;
                        Log.e("x1y2z", "error downloadgame code=" + error.getResponseCode() + " msg=" + error.getServerErrorMessage());
                    }
                });

        do {
            try {
                Thread.sleep(30);
            } catch (InterruptedException e) {
                e.printStackTrace();
            }
        } while (mDownloadingStatus);

        mDownloadingStatus = false;
    }

    public boolean isGameUpdateExists() {
        PackageInfo packageInfo = null;
        try {
           packageInfo = getPackageManager().getPackageInfo(getPackageName(), PackageManager.GET_ACTIVITIES);
        } catch (PackageManager.NameNotFoundException e) {
            e.printStackTrace();
        }
        if (packageInfo == null) return false;
        Log.d("x1y2z", "isGameUpdateExists -> currentVersion " + packageInfo.versionCode + " | mUpdateVersion " + this.mUpdateVersion);
        return this.mUpdateVersion > packageInfo.versionCode;
    }

    private void sendLoadingScreen(boolean unpacking, String filename, long current, long total) {
        new Thread(new Runnable() {
            public void run() {
                Message obtain = Message.obtain(UpdateService.this.mInHandler, 4);
                obtain.getData().putString("status", UpdateActivity.UpdateStatus.CheckUpdate.name());
                obtain.getData().putBoolean("withProgress", true);
                obtain.getData().putString("filename", filename);
                obtain.getData().putBoolean("unpacking", unpacking);
                obtain.getData().putLong("current", current);
                obtain.getData().putLong("total", total);
                obtain.replyTo = mMessenger;
                if (mActivityMessenger != null) {
                    try {
                        mActivityMessenger.send(obtain);
                    } catch (RemoteException e5) {
                        e5.printStackTrace();
                    }
                }
            }
        }).start();
    }
}