package com.samp.mobile.launcher.adapters;

import android.app.Activity;
import android.app.Dialog;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.os.Bundle;
import android.util.Log;
import android.view.View;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.Nullable;
import androidx.appcompat.app.AlertDialog;

import com.joom.paranoid.Obfuscate;
import com.samp.mobile.R;
import com.samp.mobile.game.SAMP;
import com.samp.mobile.launcher.UpdateActivity;
import com.samp.mobile.launcher.util.ButtonAnimator;
import com.samp.mobile.launcher.util.SAMPServerInfo;
import com.samp.mobile.launcher.util.SharedPreferenceCore;

import org.ini4j.Wini;

import java.io.File;
import java.io.FileWriter;
import java.io.IOException;

@Obfuscate
public class ServerInformationFragment extends Dialog {

    ServerAdapter mServerAdapter;
    SAMPServerInfo sampServerInfo;
    int position;
    Activity activity;

    public ServerInformationFragment(Activity a, ServerAdapter adapter, int position, SAMPServerInfo sampServerInfo1) {
        super(a);
        activity = a;
        mServerAdapter = adapter;
        sampServerInfo = sampServerInfo1;
        this.position = position;
    }

    @Nullable
    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.alertdialog_server);

        if (getWindow() != null) {
            getWindow().setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        }

        TextView mHostName = findViewById(R.id.server_hostname);
        TextView mIP = findViewById(R.id.server_ip);
        TextView mPort = findViewById(R.id.server_port);
        TextView mOnlineServer = findViewById(R.id.server_online);
        TextView mMode = findViewById(R.id.server_mode);
        TextView mLanguage = findViewById(R.id.server_language);
        ImageView mClose = findViewById(R.id.server_close);
        EditText mServerPassword = findViewById(R.id.server_password);
        Button mSave = findViewById(R.id.save_favorites);

        mSave.setVisibility(View.GONE);

        if (!sampServerInfo.getHasPassword())
            mServerPassword.setVisibility(View.GONE);
        else
            mServerPassword.setVisibility(View.VISIBLE);

        mHostName.setText(sampServerInfo.getServerName());
        mIP.setText(sampServerInfo.getAddress());
        mPort.setText(String.valueOf(sampServerInfo.getPort()));
        mOnlineServer.setText(sampServerInfo.getCurrentPlayerCount() + "/" + sampServerInfo.getMaxPlayerCount());
        mMode.setText(sampServerInfo.getServerMode());
        mLanguage.setText(sampServerInfo.getLanguage());

        Button mConnect = findViewById(R.id.server_connect);
        mConnect.setOnTouchListener(new ButtonAnimator(getContext(), mConnect));
        mConnect.setOnClickListener(view -> {
            File extDir = activity.getExternalFilesDir(null);
            if (extDir == null) {
                showError("Lỗi bộ nhớ", "Không truy cập được thư mục dữ liệu trên thiết bị.", false);
                return;
            }

            // 1. Kiểm tra file cấu hình settings.ini
            File settingsFile = new File(extDir, "SAMP/settings.ini");
            if (!settingsFile.exists()) {
                showError(
                        "Chưa có dữ liệu game",
                        "Không tìm thấy tệp SAMP/settings.ini. Bạn cần tải dữ liệu game trước khi vào chơi.",
                        true
                );
                return;
            }

            // 2. Kiểm tra tên nhân vật (nickname)
            Wini wini;
            try {
                wini = new Wini(settingsFile);
            } catch (IOException e) {
                showError("Lỗi đọc cấu hình", "Không thể đọc tệp settings.ini: " + e.getMessage(), false);
                return;
            }

            String nickName = wini.get("client", "name");
            if (nickName == null || nickName.trim().isEmpty()) {
                showError(
                        "Chưa đặt tên nhân vật",
                        "Vui lòng nhập tên nhân vật (ví dụ: Nguyen_Van_A) ở màn hình Sảnh hoặc tab Cài đặt trước khi vào chơi.",
                        false
                );
                return;
            }
            nickName = nickName.trim();
            if (nickName.length() < 3 || nickName.length() > 20 || nickName.contains(" ")) {
                showError(
                        "Tên nhân vật không hợp lệ",
                        "Tên nhân vật phải dài 3–20 ký tự và không có dấu cách (dùng dấu gạch dưới, ví dụ: Nguyen_Van_A).",
                        false
                );
                return;
            }

            // 3. Lưu host, port (và mật khẩu nếu có)
            try {
                wini.put("client", "host", sampServerInfo.getAddress());
                wini.put("client", "port", sampServerInfo.getPort());
                if (sampServerInfo.getHasPassword()) {
                    String pass = mServerPassword.getText().toString().trim();
                    if (!pass.isEmpty()) {
                        wini.put("client", "password", pass);
                    }
                }
                wini.store();
            } catch (IOException e) {
                Toast.makeText(activity, "Lỗi lưu cấu hình server: " + e.getMessage(), Toast.LENGTH_LONG).show();
            }

            // 4. Giữ nguyên xử lý MonetLoader gốc
            if (new SharedPreferenceCore().getBoolean(getContext(), "MLOADER")) {
                File file4 = new File(activity.getExternalMediaDirs() + "/monetloader/compat/profile.json");
                Log.d("AXL", activity.getExternalMediaDirs() + "/monetloader/compat/profile.json");
                if (file4.isDirectory()) {
                    file4.delete();
                } else if (!file4.exists()) {
                    file4.mkdir();
                    try {
                        FileWriter writer = new FileWriter(file4);
                        writer.append("{\n" +
                                "  \"gtasa_name\": \"libGTASA.so\",\n" +
                                "  \"profile_name\": \"SA-MP 0.3.7\",\n" +
                                "  \"compat_scripts\": [],\n" +
                                "  \"samp_name\": \"libsamp.so\",\n" +
                                "  \"receiveignorerpc_pattern\": \"F0B503AF2DE900????B004460068C16A20468847\",\n" +
                                "  \"cnetgame_ctor_pattern\": \"F0B503AF2DE9000788B00D46????9146????0446002079447A44\",\n" +
                                "  \"rakclientinterface_netgame_offset\": 528,\n" +
                                "  \"use_samp_touch_workaround\": true,\n" +
                                "  \"nveventinsertnewest_offset\": 2606320\n" +
                                "}");
                        writer.flush();
                        writer.close();
                    } catch (Exception e) {
                        e.printStackTrace();
                    }
                }
            }

            // 5. Kiểm tra tệp dữ liệu quan trọng trước khi khởi chạy game
            File file1 = new File(extDir, "Text/american.dxt");
            File file2 = new File(extDir, "Textures/fonts/RussianFont.png");
            if (!file1.exists() && !file2.exists()) {
                showError(
                        "Thiếu dữ liệu game",
                        "Thiếu tệp quan trọng trong thư mục Text hoặc Textures. Bấm Tải lại để kiểm tra và tải bù từ máy chủ.",
                        true
                );
                return;
            }

            activity.startActivity(new Intent(activity, SAMP.class));
            activity.finish();
            dismiss();
        });

        mClose.setOnTouchListener(new ButtonAnimator(getContext(), mClose));
        mClose.setOnClickListener(view -> dismiss());
    }

    private void showError(String title, String message, boolean offerDownload) {
        AlertDialog.Builder builder = new AlertDialog.Builder(activity)
                .setTitle(title)
                .setMessage(message)
                .setNegativeButton("Đóng", null);

        if (offerDownload) {
            builder.setPositiveButton("Tải dữ liệu ngay", (dialog, which) -> {
                Intent intent = new Intent(activity, UpdateActivity.class);
                intent.putExtra("mode", UpdateActivity.UpdateMode.GameDataUpdate.name());
                activity.startActivity(intent);
                activity.finish();
                dismiss();
            });
        }
        builder.show();
    }
}