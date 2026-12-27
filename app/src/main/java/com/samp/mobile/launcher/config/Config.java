package com.samp.mobile.launcher.config;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.util.Base64;

import com.joom.paranoid.Obfuscate;

import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;

@Obfuscate
public class Config {
    public static Context currentContext;

    public static final String SERVER_NAME = "ViceRP-VN";
    public static final String SERVER_PASSWORD = "";

    // Chuoi da ma hoa (host:port) — KHONG de lo IP/Port dang chu thuong
    private static final String FALLBACK_EP = "Z0dnDQQGHAcRWhdpFFtrYUVnFA==";
    private static final String EP_KEY = "VrP#2026!k9X$mQ";

    private static volatile String activeServerName = SERVER_NAME;
    private static volatile String activeServerIp = "";
    private static volatile int activeServerPort = 0;

    static {
        applyEndpoint(FALLBACK_EP);
    }

    // Cloudflare R2
    public static final String R2_CLIENT_CONFIG_URL = "https://pub-94b578d2171f4a8fb84ca1e280373193.r2.dev/client_config.json";
    public static final String R2_FILES_BASE_URL = "https://pub-94b578d2171f4a8fb84ca1e280373193.r2.dev/";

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

    private static void applyEndpoint(String encoded) {
        if (encoded == null || encoded.isEmpty()) return;
        try {
            byte[] data = Base64.decode(encoded.trim(), Base64.DEFAULT);
            byte[] key = EP_KEY.getBytes(StandardCharsets.UTF_8);
            byte[] out = new byte[data.length];
            for (int i = 0; i < data.length; i++) {
                out[i] = (byte) (data[i] ^ key[i % key.length]);
            }
            String plain = new String(out, StandardCharsets.UTF_8).trim();
            int sep = plain.lastIndexOf(':');
            if (sep > 0) {
                String host = plain.substring(0, sep).trim();
                int port = Integer.parseInt(plain.substring(sep + 1).trim());
                if (!host.isEmpty() && port > 0 && port <= 65535) {
                    activeServerIp = host;
                    activeServerPort = port;
                }
            }
        } catch (Exception ignored) {
        }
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
                        String name = cfg.optString("server_name", "").trim();
                        if (!name.isEmpty()) activeServerName = name;

                        String ep = cfg.optString("ep", "").trim();
                        if (!ep.isEmpty()) {
                            applyEndpoint(ep);
                        }
                    }
                }
            } catch (Exception ignored) {
            } finally {
                if (conn != null) conn.disconnect();
                if (onComplete != null) {
                    new Handler(Looper.getMainLooper()).post(onComplete);
                }
            }
        }).start();
    }
}