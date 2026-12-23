package com.samp.mobile.launcher.config;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;

import com.joom.paranoid.Obfuscate;

import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.URL;

@Obfuscate
public class Config {
    public static Context currentContext;

    // Giá trị mặc định (dùng làm fallback nếu R2 lỗi/không có mạng)
    public static final String SERVER_NAME = "ViceRP-VN";
    public static final String SERVER_IP = "157.66.101.106";
    public static final int SERVER_PORT = 7777;
    public static final String SERVER_PASSWORD = "";

    // Giá trị động lấy từ R2
    private static volatile String activeServerName = SERVER_NAME;
    private static volatile String activeServerIp = SERVER_IP;
    private static volatile int activeServerPort = SERVER_PORT;

    // Cloudflare R2
    public static final String R2_CLIENT_CONFIG_URL = "https://pub-94b578d2171f4a8fb84ca1e280373193.r2.dev/client_config.json";
    public static final String R2_FILES_BASE_URL = "https://pub-94b578d2171f4a8fb84ca1e280373193.r2.dev/";

    // Liên kết cộng đồng (thay link thật của bạn)
    public static final String DISCORD_URL = "https://discord.gg/";
    public static final String YOUTUBE_URL = "https://www.youtube.com/";
    public static final String WEBSITE_URL = "https://vicerp-vn.com/";
    public static final String FORUM_URL = "https://vicerp-vn.com/";
    public static final String SHOP_URL = "https://vicerp-vn.com/";

    public static String getServerName() {
        return activeServerName;
    }

    public static String getServerIp() {
        return activeServerIp;
    }

    public static int getServerPort() {
        return activeServerPort;
    }

    public static void fetchRemoteConfig(final Runnable onComplete) {
        new Thread(() -> {
            HttpURLConnection conn = null;
            try {
                URL url = new URL(R2_CLIENT_CONFIG_URL + "?t=" + System.currentTimeMillis());
                conn = (HttpURLConnection) url.openConnection();
                conn.setRequestMethod("GET");
                conn.setConnectTimeout(5000);
                conn.setReadTimeout(5000);
                conn.setUseCaches(false);

                if (conn.getResponseCode() == HttpURLConnection.HTTP_OK) {
                    BufferedReader reader = new BufferedReader(
                            new InputStreamReader(conn.getInputStream())
                    );
                    StringBuilder sb = new StringBuilder();
                    String line;
                    while ((line = reader.readLine()) != null) {
                        sb.append(line);
                    }
                    reader.close();

                    JSONObject root = new JSONObject(sb.toString());
                    JSONObject cfg = root.optJSONObject("client_config");
                    if (cfg != null) {
                        String host = cfg.optString("server_host", "").trim();
                        int port = cfg.optInt("server_port", 0);
                        String name = cfg.optString("server_name", "").trim();

                        if (!host.isEmpty()) activeServerIp = host;
                        if (port > 0 && port <= 65535) activeServerPort = port;
                        if (!name.isEmpty()) activeServerName = name;
                    }
                }
            } catch (Exception ignored) {
                // Giữ nguyên giá trị mặc định nếu không tải được R2
            } finally {
                if (conn != null) conn.disconnect();
                if (onComplete != null) {
                    new Handler(Looper.getMainLooper()).post(onComplete);
                }
            }
        }).start();
    }
}