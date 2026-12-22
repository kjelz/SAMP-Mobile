package com.samp.mobile.launcher.config;

import android.content.Context;

import com.joom.paranoid.Obfuscate;

@Obfuscate
public class Config {
    public static Context currentContext;

    // Thông tin máy chủ duy nhất ViceRP-VN
    public static final String SERVER_NAME = "ViceRP-VN";
    public static final String SERVER_IP = "YOUR_SERVER_IP";
    public static final int SERVER_PORT = 7777;
    public static final String SERVER_PASSWORD = "";

    // Cloudflare R2
    public static final String R2_CLIENT_CONFIG_URL = "https://pub-94b578d2171f4a8fb84ca1e280373193.r2.dev/client_config.json";
    public static final String R2_FILES_BASE_URL = "https://pub-94b578d2171f4a8fb84ca1e280373193.r2.dev/";

    // Liên kết cộng đồng (thay link thật của bạn)
    public static final String DISCORD_URL = "https://discord.gg/";
    public static final String YOUTUBE_URL = "https://www.youtube.com/";
    public static final String WEBSITE_URL = "https://vicerp-vn.com/";
    public static final String FORUM_URL = "https://vicerp-vn.com/";
    public static final String SHOP_URL = "https://vicerp-vn.com/";
}