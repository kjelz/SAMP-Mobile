package com.samp.mobile.launcher.fragments;

import android.animation.ObjectAnimator;
import android.content.DialogInterface;
import android.content.Intent;
import android.media.MediaPlayer;
import android.net.Uri;
import android.os.Bundle;
import android.text.TextUtils;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.LinearInterpolator;
import android.widget.EditText;
import android.widget.ImageButton;
import android.widget.ImageView;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.appcompat.app.AlertDialog;
import androidx.fragment.app.Fragment;

import com.joom.paranoid.Obfuscate;
import com.samp.mobile.R;
import com.samp.mobile.game.SAMP;
import com.samp.mobile.launcher.MainActivity;
import com.samp.mobile.launcher.SplashActivity;
import com.samp.mobile.launcher.config.Config;
import com.samp.mobile.launcher.util.SampQueryAPI;
import com.samp.mobile.launcher.util.SharedPreferenceCore;

import org.ini4j.Wini;

import java.io.File;
import java.io.IOException;
import java.net.DatagramSocket;
import java.util.regex.Pattern;

@Obfuscate
public class HomeFragment extends Fragment {

    private static final String PREF_BGM_MUTED = "BGM_MUTED";
    private static final Pattern NICKNAME_PATTERN = Pattern.compile("^[A-Za-z0-9_]{3,20}$");

    private EditText mNicknameInput;
    private TextView mServerStatus;
    private TextView mDockStatusTitle;
    private TextView mDockStatusSub;

    // Nhạc sảnh + đĩa quay
    private MediaPlayer mLobbyBgm;
    private ImageView mVinylView;
    private TextView mMusicStateText;
    private View mMusicPill;
    private ObjectAnimator mVinylAnimator;
    private boolean mBgmMuted = false;
    private int mLobbyBgmResId = 0;

    @Nullable
    @Override
    public View onCreateView(@NonNull LayoutInflater inflater, @Nullable ViewGroup container, @Nullable Bundle savedInstanceState) {
        View view = inflater.inflate(R.layout.fragment_home, container, false);

        mNicknameInput = view.findViewById(R.id.home_nickname);
        mServerStatus = view.findViewById(R.id.vrp_server_status);
        mDockStatusTitle = view.findViewById(R.id.vrp_dock_status_title);
        mDockStatusSub = view.findViewById(R.id.vrp_dock_status_sub);
        mVinylView = view.findViewById(R.id.home_vinyl);
        mMusicStateText = view.findViewById(R.id.home_music_state);
        mMusicPill = view.findViewById(R.id.home_music_pill);

        View btnPlay = view.findViewById(R.id.vrp_btn_play_main);
        ImageButton btnSettings = view.findViewById(R.id.vrp_btn_settings);
        ImageButton btnExit = view.findViewById(R.id.vrp_btn_exit);
        View btnYoutube = view.findViewById(R.id.youtube_logo);
        View btnDiscord = view.findViewById(R.id.discord_logo);
        View btnShop = view.findViewById(R.id.internet_button);
        View navForum = view.findViewById(R.id.vrp_nav_forum);
        View navWeb = view.findViewById(R.id.vrp_nav_web);

        loadSavedNickname();
        setupLobbyMusic();

        if (btnPlay != null) {
            btnPlay.setOnClickListener(v -> validateAndConnect());
        }
        if (btnSettings != null) {
            btnSettings.setOnClickListener(v -> {
                if (getActivity() instanceof MainActivity) {
                    ((MainActivity) getActivity()).openSettings();
                }
            });
        }
        if (btnExit != null) {
            btnExit.setOnClickListener(v -> {
                releaseLobbyMusic();
                if (getActivity() != null) {
                    getActivity().finishAffinity();
                }
            });
        }

        if (btnYoutube != null) btnYoutube.setOnClickListener(v -> openUrl(Config.YOUTUBE_URL));
        if (btnDiscord != null) btnDiscord.setOnClickListener(v -> openUrl(Config.DISCORD_URL));
        if (btnShop != null) btnShop.setOnClickListener(v -> openUrl(Config.SHOP_URL));
        if (navForum != null) navForum.setOnClickListener(v -> openUrl(Config.FORUM_URL));
        if (navWeb != null) navWeb.setOnClickListener(v -> openUrl(Config.WEBSITE_URL));

        querySingleServerStatus();

        return view;
    }

    private String resolveServerHost() {
        if (getContext() != null) {
            String remoteHost = new SharedPreferenceCore().getString(getContext().getApplicationContext(), "REMOTE_HOST");
            if (remoteHost != null && !remoteHost.trim().isEmpty()) {
                return remoteHost.trim();
            }
        }
        return Config.getServerIp() != null ? Config.getServerIp().trim() : "";
    }

    private int resolveServerPort() {
        if (getContext() != null) {
            int remotePort = new SharedPreferenceCore().getInt(getContext().getApplicationContext(), "REMOTE_PORT");
            if (remotePort > 0) {
                return remotePort;
            }
        }
        return Config.getServerPort();
    }

    private String resolveServerName() {
        if (getContext() != null) {
            String remoteName = new SharedPreferenceCore().getString(getContext().getApplicationContext(), "REMOTE_SERVER_NAME");
            if (remoteName != null && !remoteName.trim().isEmpty()) {
                return remoteName.trim();
            }
        }
        return Config.SERVER_NAME;
    }

    private void setupLobbyMusic() {
        if (getContext() == null || mMusicPill == null) return;
        mLobbyBgmResId = getResources().getIdentifier("bgm_lobby", "raw", getContext().getPackageName());
        if (mLobbyBgmResId == 0) {
            mMusicPill.setVisibility(View.GONE);
            return;
        }

        if (mVinylView != null) {
            mVinylAnimator = ObjectAnimator.ofFloat(mVinylView, "rotation", 0f, 360f);
            mVinylAnimator.setDuration(6000);
            mVinylAnimator.setRepeatCount(ObjectAnimator.INFINITE);
            mVinylAnimator.setInterpolator(new LinearInterpolator());
        }

        mBgmMuted = new SharedPreferenceCore().getBoolean(getContext().getApplicationContext(), PREF_BGM_MUTED);
        try {
            mLobbyBgm = MediaPlayer.create(getContext(), mLobbyBgmResId);
            if (mLobbyBgm != null) {
                mLobbyBgm.setLooping(true);
                mLobbyBgm.setVolume(0.75f, 0.75f);
            }
        } catch (Exception ignored) {
        }

        applyLobbyMusicState();

        mMusicPill.setOnClickListener(v -> {
            mBgmMuted = !mBgmMuted;
            if (getContext() != null) {
                new SharedPreferenceCore().setBoolean(getContext().getApplicationContext(), PREF_BGM_MUTED, mBgmMuted);
            }
            applyLobbyMusicState();
        });
    }

    private void applyLobbyMusicState() {
        if (mBgmMuted) {
            if (mLobbyBgm != null && mLobbyBgm.isPlaying()) {
                mLobbyBgm.pause();
            }
            if (mVinylAnimator != null && mVinylAnimator.isStarted()) {
                mVinylAnimator.pause();
            }
            if (mMusicStateText != null) {
                mMusicStateText.setText("Đã tắt");
            }
        } else {
            if (mLobbyBgm != null && !mLobbyBgm.isPlaying()) {
                try {
                    mLobbyBgm.start();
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
                mMusicStateText.setText("Đang phát");
            }
        }
    }

    private void releaseLobbyMusic() {
        if (mVinylAnimator != null) {
            mVinylAnimator.cancel();
            mVinylAnimator = null;
        }
        if (mLobbyBgm != null) {
            try {
                if (mLobbyBgm.isPlaying()) {
                    mLobbyBgm.stop();
                }
                mLobbyBgm.release();
            } catch (Exception ignored) {
            }
            mLobbyBgm = null;
        }
    }

    private File getSettingsFile() {
        if (getContext() == null) return null;
        return new File(getContext().getExternalFilesDir(null), "SAMP/settings.ini");
    }

    private void loadSavedNickname() {
        File iniFile = getSettingsFile();
        if (iniFile == null || !iniFile.exists()) return;
        try {
            Wini wini = new Wini(iniFile);
            String name = wini.get("client", "name");
            if (name != null && !name.trim().isEmpty() && mNicknameInput != null) {
                mNicknameInput.setText(name.trim());
            }
        } catch (IOException ignored) {
        }
    }

    private void validateAndConnect() {
        if (getContext() == null || getActivity() == null) return;

        // 1. Kiểm tra tên nhân vật
        String nick = mNicknameInput != null ? mNicknameInput.getText().toString().trim() : "";
        if (TextUtils.isEmpty(nick)) {
            showAlert("Chưa nhập tên nhân vật", "Vui lòng nhập tên nhân vật (ví dụ: Dao_Xuan_Kien) trước khi vào game.");
            return;
        }
        if (!NICKNAME_PATTERN.matcher(nick).matches()) {
            showAlert("Tên không hợp lệ", "Tên chỉ được dùng chữ không dấu, số và dấu gạch dưới (_), dài 3–20 ký tự, không có khoảng trắng.");
            return;
        }

        // 2. Kiểm tra file cấu hình SAMP/settings.ini & dữ liệu game
        File filesRoot = getContext().getExternalFilesDir(null);
        File iniFile = new File(filesRoot, "SAMP/settings.ini");
        File texdbDir = new File(filesRoot, "texdb");
        if (!iniFile.exists() || !texdbDir.exists()) {
            new AlertDialog.Builder(getContext())
                    .setTitle("Thiếu dữ liệu game")
                    .setMessage("Chưa tìm thấy đầy đủ file dữ liệu của ViceRP-VN trên máy. Bạn có muốn tải ngay không?")
                    .setPositiveButton("Tải ngay", (DialogInterface dialog, int which) -> {
                        Intent intent = new Intent(getActivity(), SplashActivity.class);
                        startActivity(intent);
                        getActivity().finish();
                    })
                    .setNegativeButton("Đóng", null)
                    .show();
            return;
        }

        // 3. Lấy host/port từ R2 (ưu tiên) hoặc dự phòng Config (không log/toast địa chỉ)
        String host = resolveServerHost();
        int port = resolveServerPort();
        if (TextUtils.isEmpty(host) || "YOUR_SERVER_IP".equals(host) || port <= 0) {
            showAlert("Chưa thể kết nối", "Không lấy được thông tin máy chủ. Vui lòng mở lại Launcher để đồng bộ.");
            return;
        }

        // 4. Anti-Cheat: khóa cờ & ghi đè cấu hình máy chủ duy nhất
        SharedPreferenceCore prefs = new SharedPreferenceCore();
        prefs.setBoolean(getContext().getApplicationContext(), "MODIFIED_DATA", false);
        prefs.setBoolean(getContext().getApplicationContext(), "MLOADER", false);
        prefs.setBoolean(getContext().getApplicationContext(), "AIM", false);

        try {
            Wini wini = new Wini(iniFile);
            wini.put("client", "name", nick);
            wini.put("client", "host", host);
            wini.put("client", "port", port);
            wini.put("client", "password", Config.SERVER_PASSWORD);
            wini.put("gui", "autoaim", false);
            wini.store();
        } catch (IOException e) {
            showAlert("Lỗi lưu cấu hình", "Không thể ghi file settings.ini: " + e.getMessage());
            return;
        }

        // Dừng nhạc sảnh trước khi vào game
        releaseLobbyMusic();

        // 5. Vào game
        Intent intent = new Intent(getActivity(), SAMP.class);
        startActivity(intent);
    }

    private void querySingleServerStatus() {
        String host = resolveServerHost();
        int port = resolveServerPort();
        String serverName = resolveServerName();

        if (TextUtils.isEmpty(host) || "YOUR_SERVER_IP".equals(host) || port <= 0) {
            if (mServerStatus != null) {
                mServerStatus.setText("Sẵn sàng kết nối");
            }
            return;
        }
        new Thread(() -> {
            SampQueryAPI query = null;
            try {
                query = new SampQueryAPI(host, port);
                if (query.mo7166d()) {
                    String[] info = query.mo7164b();
                    String online = info[1];
                    String max = info[2];
                    if (getActivity() != null) {
                        getActivity().runOnUiThread(() -> {
                            if (mServerStatus != null) {
                                mServerStatus.setText("Trực tuyến: " + online + "/" + max + " người chơi");
                            }
                            if (mDockStatusTitle != null) {
                                mDockStatusTitle.setText(serverName + " • " + online + "/" + max);
                            }
                            if (mDockStatusSub != null) {
                                mDockStatusSub.setText("Nhấn VÀO CHƠI để kết nối trực tiếp máy chủ");
                            }
                        });
                    }
                } else if (getActivity() != null) {
                    getActivity().runOnUiThread(() -> {
                        if (mServerStatus != null) {
                            mServerStatus.setText("Máy chủ đang bảo trì");
                        }
                    });
                }
            } catch (Exception ignored) {
            } finally {
                if (query != null) {
                    DatagramSocket s = query.f7277a;
                    if (s != null) s.close();
                }
            }
        }).start();
    }

    private void openUrl(String url) {
        if (getContext() == null || TextUtils.isEmpty(url)) return;
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        } catch (Exception e) {
            Toast.makeText(getContext(), "Không mở được liên kết", Toast.LENGTH_SHORT).show();
        }
    }

    private void showAlert(String title, String message) {
        if (getContext() == null) return;
        new AlertDialog.Builder(getContext())
                .setTitle(title)
                .setMessage(message)
                .setPositiveButton("Đã hiểu", null)
                .show();
    }

    @Override
    public void onPause() {
        super.onPause();
        if (mLobbyBgm != null && mLobbyBgm.isPlaying()) {
            mLobbyBgm.pause();
        }
        if (mVinylAnimator != null && mVinylAnimator.isStarted()) {
            mVinylAnimator.pause();
        }
    }

    @Override
    public void onResume() {
        super.onResume();
        if (getContext() != null && mLobbyBgmResId != 0 && mLobbyBgm != null) {
            mBgmMuted = new SharedPreferenceCore().getBoolean(getContext().getApplicationContext(), PREF_BGM_MUTED);
            applyLobbyMusicState();
        }
    }

    @Override
    public void onDestroyView() {
        releaseLobbyMusic();
        super.onDestroyView();
    }
}