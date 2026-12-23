package com.samp.mobile.launcher.fragments;

import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Bundle;
import android.text.Editable;
import android.text.TextWatcher;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.SeekBar;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import androidx.appcompat.app.AlertDialog;
import androidx.appcompat.widget.SwitchCompat;
import androidx.fragment.app.Fragment;

import com.joom.paranoid.Obfuscate;
import com.samp.mobile.R;
import com.samp.mobile.launcher.MainActivity;
import com.samp.mobile.launcher.UpdateActivity;
import com.samp.mobile.launcher.util.SharedPreferenceCore;

import org.ini4j.Wini;

import java.io.File;
import java.io.IOException;

@Obfuscate
public class SettingsFragment extends Fragment {

    Wini mWini = null;
    EditText mNickName;
    SwitchCompat mKeyboardSwitch;
    SwitchCompat mVoiceSwitch;
    SwitchCompat mModifySwitch;
    SwitchCompat mFPSSwitch;
    SwitchCompat mMonetSwitch;
    SeekBar mMessagesSeekBar;
    TextView mMessagesText;
    SeekBar mFPSSeekBar;
    TextView mFPSText;
    TextView mVersionInfoText;
    Button mRepairGameBtn;
    Button mCopyDeviceInfoBtn;

    String[] titles = {"0.3.7", "0.3.7-R1", "0.3.7-R3", "0.3.7-R4", "0.3.7-R5"};

    Spinner autoCompleteTextView;
    ArrayAdapter<String> adapter;

    @Override
    public View onCreateView(LayoutInflater layoutInflater, ViewGroup viewGroup, Bundle bundle) {
        View view = layoutInflater.inflate(R.layout.fragment_settings, viewGroup, false);

        if (getActivity() instanceof MainActivity) {
            ((MainActivity) getActivity()).hideKeyboard(getActivity());
        }

        mNickName = view.findViewById(R.id.settings_nickname);
        autoCompleteTextView = view.findViewById(R.id.spinner);
        mKeyboardSwitch = view.findViewById(R.id.keyboard_switch);
        mFPSSwitch = view.findViewById(R.id.fps_switch);
        mMonetSwitch = view.findViewById(R.id.monet_switch);
        mVoiceSwitch = view.findViewById(R.id.voice_switch);
        mModifySwitch = view.findViewById(R.id.modify_switch);
        mMessagesSeekBar = view.findViewById(R.id.messages_seekbar);
        mMessagesText = view.findViewById(R.id.messages_count);
        mFPSSeekBar = view.findViewById(R.id.fps_seekbar);
        mFPSText = view.findViewById(R.id.fps_count);
        mVersionInfoText = view.findViewById(R.id.settings_version_info);
        mRepairGameBtn = view.findViewById(R.id.btn_repair_game);
        mCopyDeviceInfoBtn = view.findViewById(R.id.btn_copy_device_info);

        adapter = new ArrayAdapter<>(getActivity(), androidx.appcompat.R.layout.support_simple_spinner_dropdown_item, titles);
        adapter.setDropDownViewResource(androidx.appcompat.R.layout.support_simple_spinner_dropdown_item);
        autoCompleteTextView.setAdapter(adapter);

        File file = new File(getActivity().getExternalFilesDir(null) + "/SAMP/settings.ini");
        try {
            if (file.exists()) {
                mWini = new Wini(file);
                mNickName.setText(mWini.get("client", "name"));
                mWini.put("gui", "autoaim", false);
                mWini.store();
            }
        } catch (IOException e) {
            e.printStackTrace();
        }

        // Anti-Cheat: ẩn và khóa cứng modify / monetloader / auto-aim
        enforceAntiCheatFlags();

        // Hiển thị phiên bản Launcher
        String appVersion = getAppVersionName();
        if (mVersionInfoText != null) {
            mVersionInfoText.setText("Phiên bản Launcher: " + appVersion + " • ViceRP-VN");
        }

        // Nút Kiểm tra / Sửa lỗi game
        if (mRepairGameBtn != null) {
            mRepairGameBtn.setOnClickListener(new View.OnClickListener() {
                @Override
                public void onClick(View v) {
                    new AlertDialog.Builder(requireContext())
                            .setTitle("Kiểm tra / Sửa lỗi game")
                            .setMessage("Launcher sẽ đối chiếu toàn bộ dữ liệu với máy chủ ViceRP-VN và tự tải lại các tệp bị thiếu hoặc lỗi.")
                            .setPositiveButton("Kiểm tra ngay", new DialogInterface.OnClickListener() {
                                @Override
                                public void onClick(DialogInterface dialog, int which) {
                                    dialog.dismiss();
                                    Intent intent = new Intent(requireContext(), UpdateActivity.class);
                                    intent.putExtra("mode", UpdateActivity.UpdateMode.GameDataUpdate.name());
                                    startActivity(intent);
                                }
                            })
                            .setNegativeButton("Hủy", null)
                            .show();
                }
            });
        }

        // Nút Sao chép thông tin thiết bị để gửi hỗ trợ trên Discord
        if (mCopyDeviceInfoBtn != null) {
            mCopyDeviceInfoBtn.setOnClickListener(new View.OnClickListener() {
                @Override
                public void onClick(View v) {
                    String deviceInfo = buildDeviceInfoText();
                    ClipboardManager clipboard = (ClipboardManager) requireContext().getSystemService(Context.CLIPBOARD_SERVICE);
                    if (clipboard != null) {
                        clipboard.setPrimaryClip(ClipData.newPlainText("ViceRP Device Info", deviceInfo));
                        Toast.makeText(requireContext(), "Đã sao chép thông tin thiết bị!", Toast.LENGTH_SHORT).show();
                    }
                }
            });
        }

        autoCompleteTextView.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override
            public void onItemSelected(AdapterView<?> parent, View view, int position, long id) {
                new SharedPreferenceCore().setInt(requireContext().getApplicationContext(), "VERSION", 0);
                File file = new File(getActivity().getExternalFilesDir(null) + "/SAMP/settings.ini");
                if (file.exists()) {
                    try {
                        if (mWini != null) {
                            mWini.put("client", "version", titles[0]);
                            mWini.store();
                        }
                    } catch (IOException e) {
                        e.printStackTrace();
                    }
                }
            }

            @Override
            public void onNothingSelected(AdapterView<?> parent) {
            }
        });

        mNickName.addTextChangedListener(new TextWatcher() {
            @Override
            public void beforeTextChanged(CharSequence charSequence, int i, int i1, int i2) {
            }

            @Override
            public void onTextChanged(CharSequence charSequence, int i, int i1, int i2) {
                String text = charSequence.toString();
                File file = new File(getActivity().getExternalFilesDir(null) + "/SAMP/settings.ini");
                if (file.exists()) {
                    try {
                        if (mWini != null) {
                            mWini.put("client", "name", text);
                            mWini.store();
                        }
                    } catch (IOException e) {
                        e.printStackTrace();
                    }
                }
            }

            @Override
            public void afterTextChanged(Editable editable) {
            }
        });

        mKeyboardSwitch.setOnCheckedChangeListener(new CompoundButton.OnCheckedChangeListener() {
            @Override
            public void onCheckedChanged(CompoundButton compoundButton, boolean b) {
                new SharedPreferenceCore().setBoolean(requireContext().getApplicationContext(), "ANDROID_KEYBOARD", b);
                try {
                    if (mWini != null) {
                        mWini.put("gui", "androidkeyboard", b);
                        mWini.store();
                    }
                } catch (IOException e) {
                    e.printStackTrace();
                }
            }
        });

        mFPSSwitch.setOnCheckedChangeListener(new CompoundButton.OnCheckedChangeListener() {
            @Override
            public void onCheckedChanged(CompoundButton compoundButton, boolean b) {
                new SharedPreferenceCore().setBoolean(requireContext().getApplicationContext(), "FPS_DISPLAY", b);
                try {
                    if (mWini != null) {
                        mWini.put("gui", "fps", b ? 1 : 0);
                        mWini.store();
                    }
                } catch (IOException e) {
                    e.printStackTrace();
                }
            }
        });

        mMessagesSeekBar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                int realProgress = 6;
                switch (progress) {
                    case 0:
                        realProgress = 6;
                        break;
                    case 1:
                        realProgress = 9;
                        break;
                    case 2:
                        realProgress = 12;
                        break;
                    case 3:
                        realProgress = 15;
                        break;
                }
                new SharedPreferenceCore().setInt(requireContext().getApplicationContext(), "MESSAGE_COUNT", realProgress);
                File file = new File(getActivity().getExternalFilesDir(null) + "/SAMP/settings.ini");
                if (file.exists()) {
                    try {
                        if (mWini != null) {
                            mWini.put("gui", "ChatMaxMessages", realProgress);
                            mWini.store();
                        }
                    } catch (IOException e) {
                        e.printStackTrace();
                    }
                }
                mMessagesText.setText(String.valueOf(realProgress));
            }

            public void onStartTrackingTouch(SeekBar seekBar) {
            }

            public void onStopTrackingTouch(SeekBar seekBar) {
            }
        });

        mFPSSeekBar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                int realProgress = 60;
                switch (progress) {
                    case 0:
                        realProgress = 30;
                        break;
                    case 1:
                        realProgress = 60;
                        break;
                    case 2:
                        realProgress = 90;
                        break;
                    case 3:
                        realProgress = 120;
                        break;
                }
                new SharedPreferenceCore().setInt(requireContext().getApplicationContext(), "FPS_LIMIT", realProgress);
                File file = new File(getActivity().getExternalFilesDir(null) + "/SAMP/settings.ini");
                if (file.exists()) {
                    try {
                        if (mWini != null) {
                            mWini.put("gui", "FPSLimit", realProgress);
                            mWini.store();
                        }
                    } catch (IOException e) {
                        e.printStackTrace();
                    }
                }
                mFPSText.setText(String.valueOf(realProgress));
            }

            public void onStartTrackingTouch(SeekBar seekBar) {
            }

            public void onStopTrackingTouch(SeekBar seekBar) {
            }
        });

        return view;
    }

    private String getAppVersionName() {
        try {
            PackageInfo info = requireContext().getPackageManager()
                    .getPackageInfo(requireContext().getPackageName(), 0);
            return info.versionName + " (" + info.versionCode + ")";
        } catch (PackageManager.NameNotFoundException e) {
            return "1.0";
        }
    }

    private String buildDeviceInfoText() {
        String gpu = new SharedPreferenceCore().getString(requireContext().getApplicationContext(), "GPU_TYPE");
        if (gpu == null || gpu.isEmpty()) {
            gpu = "Chưa rõ";
        }
        String abi = (Build.SUPPORTED_ABIS != null && Build.SUPPORTED_ABIS.length > 0)
                ? Build.SUPPORTED_ABIS[0]
                : Build.CPU_ABI;

        return "ViceRP-VN Device Info\n"
                + "Launcher: " + getAppVersionName() + "\n"
                + "Package: " + requireContext().getPackageName() + "\n"
                + "Device: " + Build.MANUFACTURER + " " + Build.MODEL + "\n"
                + "Android: " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT + ")\n"
                + "CPU ABI: " + abi + "\n"
                + "GPU: " + gpu;
    }

    private void enforceAntiCheatFlags() {
        SharedPreferenceCore prefs = new SharedPreferenceCore();
        prefs.setBoolean(requireContext().getApplicationContext(), "MODIFIED_DATA", false);
        prefs.setBoolean(requireContext().getApplicationContext(), "MLOADER", false);
        prefs.setBoolean(requireContext().getApplicationContext(), "AIM", false);

        if (mModifySwitch != null) {
            mModifySwitch.setChecked(false);
            mModifySwitch.setEnabled(false);
            mModifySwitch.setVisibility(View.GONE);
        }
        if (mMonetSwitch != null) {
            mMonetSwitch.setChecked(false);
            mMonetSwitch.setEnabled(false);
            mMonetSwitch.setVisibility(View.GONE);
        }
        if (mVoiceSwitch != null) {
            mVoiceSwitch.setChecked(false);
            mVoiceSwitch.setEnabled(false);
            mVoiceSwitch.setVisibility(View.GONE);
        }

        try {
            if (mWini != null) {
                mWini.put("gui", "autoaim", false);
                mWini.store();
            }
        } catch (IOException e) {
            e.printStackTrace();
        }
    }

    @Override
    public void onResume() {
        super.onResume();

        mKeyboardSwitch.setChecked(new SharedPreferenceCore().getBoolean(requireContext().getApplicationContext(), "ANDROID_KEYBOARD"));
        mFPSSwitch.setChecked(new SharedPreferenceCore().getBoolean(requireContext().getApplicationContext(), "FPS_DISPLAY"));
        enforceAntiCheatFlags();
        autoCompleteTextView.setSelection(0);

        int fps = new SharedPreferenceCore().getInt(getContext(), "FPS_LIMIT");
        switch (fps) {
            case 30:
                mFPSSeekBar.setProgress(0);
                break;
            case 60:
                mFPSSeekBar.setProgress(1);
                break;
            case 90:
                mFPSSeekBar.setProgress(2);
                break;
            case 120:
                mFPSSeekBar.setProgress(3);
                break;
        }
        mFPSText.setText(String.valueOf(fps));

        int message = new SharedPreferenceCore().getInt(getContext(), "MESSAGE_COUNT");
        switch (message) {
            case 6:
                mMessagesSeekBar.setProgress(0);
                break;
            case 9:
                mMessagesSeekBar.setProgress(1);
                break;
            case 12:
                mMessagesSeekBar.setProgress(2);
                break;
            case 15:
                mMessagesSeekBar.setProgress(3);
                break;
        }
        mMessagesText.setText(String.valueOf(message));
    }
}