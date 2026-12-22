package com.samp.mobile.launcher.fragments;

import android.content.DialogInterface;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.text.TextUtils;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.ImageButton;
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
import com.samp.mobile.launcher.UpdateActivity;
import com.samp.mobile.launcher.config.Config;
import com.samp.mobile.launcher.util.SampQueryAPI;

import org.ini4j.Wini;

import java.io.File;
import java.io.IOException;
import java.net.DatagramSocket;
import java.util.regex.Pattern;

@Obfuscate
public class HomeFragment extends Fragment {

    private static final Pattern NICKNAME_PATTERN = Pattern.compile("^[A-Za-z0-9_]{3,20}$");

    private EditText mNicknameInput;
    private TextView mServerStatus;
    private TextView mDockStatusTitle;
    private TextView mDockStatusSub;

    @Nullable
    @Override
    public View onCreateView(@NonNull LayoutInflater inflater, @Nullable ViewGroup container, @Nullable Bundle savedInstanceState) {
        View view = inflater.inflate(R.layout.fragment_home, container, false);

        mNicknameInput = view.findViewById(R.id.home_nickname);
        mServerStatus = view.findViewById(R.id.vrp_server_status);
        mDockStatusTitle = view.findViewById(R.id.vrp_dock_status_title);
        mDockStatusSub = view.findViewById(R.id.vrp_dock_status_sub);

        View btnPlay = view.findViewById(R.id.vrp_btn_play_main);
        ImageButton btnSettings = view.findViewById(R.id.vrp_btn_settings);
        ImageButton btnExit = view.findViewById(R.id.vrp_btn_exit);
        View btnYoutube = view.findViewById(R.id.youtube_logo);
        View btnDiscord = view.findViewById(R.id.discord_logo);
        View btnShop = view.findViewById(R.id.internet_button);
        View navForum = view.findViewById(R.id.vrp_nav_forum);
        View navWeb = view.findViewById(R.id.vrp_nav_web);

        loadSavedNickname();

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
            showAlert("Chưa nhập tên nhân vật", "Vui lòng nhập tên nhân vật (ví dụ: Nguyen_Nam) trước khi vào game.");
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
                        Intent intent = new Intent(getActivity(), UpdateActivity.class);
                        intent.putExtra("mode", UpdateActivity.UpdateMode.GameDataUpdate.name());
                        startActivity(intent);
                    })
                    .setNegativeButton("Đóng", null)
                    .show();
            return;
        }

        // 3. Ghi đè IP/Port duy nhất từ Config (chống chỉnh sửa settings.ini bằng file manager)
        try {
            Wini wini = new Wini(iniFile);
            wini.put("client", "name", nick);
            wini.put("client", "host", Config.SERVER_IP);
            wini.put("client", "port", Config.SERVER_PORT);
            wini.put("client", "password", Config.SERVER_PASSWORD);
            wini.store();
        } catch (IOException e) {
            showAlert("Lỗi lưu cấu hình", "Không thể ghi file settings.ini: " + e.getMessage());
            return;
        }

        // 4. Vào game
        Intent intent = new Intent(getActivity(), SAMP.class);
        startActivity(intent);
    }

    private void querySingleServerStatus() {
        if ("YOUR_SERVER_IP".equals(Config.SERVER_IP)) {
            if (mServerStatus != null) mServerStatus.setText("● Chưa cấu hình IP trong Config.java");
            return;
        }
        new Thread(() -> {
            SampQueryAPI query = null;
            try {
                query = new SampQueryAPI(Config.SERVER_IP, Config.SERVER_PORT);
                if (query.mo7166d()) {
                    String[] info = query.mo7164b();
                    String online = info[1];
                    String max = info[2];
                    if (getActivity() != null) {
                        getActivity().runOnUiThread(() -> {
                            if (mServerStatus != null) {
                                mServerStatus.setText("● Trực tuyến: " + online + "/" + max + " người chơi");
                            }
                            if (mDockStatusTitle != null) {
                                mDockStatusTitle.setText(Config.SERVER_NAME + " • " + online + "/" + max);
                            }
                            if (mDockStatusSub != null) {
                                mDockStatusSub.setText("Nhấn VÀO CHƠI để kết nối trực tiếp máy chủ");
                            }
                        });
                    }
                } else if (getActivity() != null) {
                    getActivity().runOnUiThread(() -> {
                        if (mServerStatus != null) mServerStatus.setText("● Máy chủ đang bảo trì / không phản hồi");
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
}