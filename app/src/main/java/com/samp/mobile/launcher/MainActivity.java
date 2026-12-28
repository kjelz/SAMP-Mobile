package com.samp.mobile.launcher;

import android.app.Activity;
import android.content.Context;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;
import android.view.inputmethod.InputMethodManager;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.appcompat.app.AppCompatActivity;
import androidx.fragment.app.Fragment;
import androidx.fragment.app.FragmentManager;
import androidx.fragment.app.FragmentPagerAdapter;

import com.google.android.material.tabs.TabLayout;
import com.joom.paranoid.Obfuscate;
import com.samp.mobile.R;
import com.samp.mobile.launcher.config.Config;
import com.samp.mobile.launcher.fragments.HomeFragment;
import com.samp.mobile.launcher.fragments.SettingsFragment;
import com.samp.mobile.launcher.util.ConfigValidator;
import com.samp.mobile.launcher.util.SAMPServerInfo;
import com.samp.mobile.launcher.util.ViewPagerWithoutSwipe;

import java.io.File;
import java.util.ArrayList;

@Obfuscate
public class MainActivity extends AppCompatActivity {

    // Giữ static list rỗng để các adapter cũ không lỗi biên dịch
    public static ArrayList<SAMPServerInfo> mServersList = new ArrayList<>();
    public static ArrayList<SAMPServerInfo> mFavoriteServersList = new ArrayList<>();

    private ViewPagerWithoutSwipe mPager;

    @Override
    protected void onCreate(@Nullable Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        FemaleAssetSync.startAsync(this);
        setContentView(R.layout.activity_main);
        enableImmersiveFullscreen();

        Config.currentContext = this;
        ConfigValidator.validateConfigFiles(this);

        File updateApk = new File(getExternalFilesDir(null) + "/download/update.apk");
        if (updateApk.exists()) {
            updateApk.delete();
        }

        // Khóa danh sách chỉ duy nhất 1 server ViceRP-VN
        mServersList = new ArrayList<>();
        mFavoriteServersList = new ArrayList<>();
        SAMPServerInfo onlyServer = new SAMPServerInfo();
        onlyServer.setId(0);
        onlyServer.setServerName(Config.SERVER_NAME);
        onlyServer.setAddress(Config.getServerIp());
        onlyServer.setPort(Config.getServerPort());
        onlyServer.setServerStatus(SAMPServerInfo.Status.ONLINE);
        mServersList.add(onlyServer);

        mPager = findViewById(R.id.fragment_place);
        mPager.setAdapter(new ViewPagerAdapter(getSupportFragmentManager()));
        mPager.setCurrentItem(0, false);

        // Ẩn hoàn toàn thanh TabLayout cũ
        TabLayout tabLayout = findViewById(R.id.constraintLayout);
        if (tabLayout != null) {
            tabLayout.setVisibility(View.GONE);
        }
    }

    @SuppressWarnings("deprecation")
    private void enableImmersiveFullscreen() {
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }

        View decorView = getWindow().getDecorView();
        decorView.setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_FULLSCREEN
        );
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            enableImmersiveFullscreen();
        }
    }

    public void openSettings() {
        hideKeyboard(this);
        getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);
        if (mPager != null) {
            mPager.setCurrentItem(1, true);
        }
    }

    public void openHome() {
        if (mPager != null) {
            mPager.setCurrentItem(0, true);
        }
    }

    public final ArrayList<SAMPServerInfo> getServerList() {
        return mServersList;
    }

    public final ArrayList<SAMPServerInfo> getFavoriteServerList() {
        return mFavoriteServersList;
    }

    public void refreshFavoriteServers() {
        // Đã khóa chỉ 1 server ViceRP-VN
    }

    public static void hideKeyboard(Activity activity) {
        InputMethodManager inputManager = (InputMethodManager) activity
                .getSystemService(Context.INPUT_METHOD_SERVICE);
        View currentFocusedView = activity.getCurrentFocus();
        if (currentFocusedView != null && inputManager != null) {
            inputManager.hideSoftInputFromWindow(currentFocusedView.getWindowToken(), InputMethodManager.HIDE_NOT_ALWAYS);
        }
    }

    public class ViewPagerAdapter extends FragmentPagerAdapter {
        public ViewPagerAdapter(FragmentManager fragmentManager) {
            super(fragmentManager, BEHAVIOR_RESUME_ONLY_CURRENT_FRAGMENT);
        }

        @NonNull
        @Override
        public Fragment getItem(int position) {
            if (position == 1) {
                return new SettingsFragment();
            }
            return new HomeFragment();
        }

        @Override
        public int getCount() {
            return 2;
        }
    }

    @Override
    public void onBackPressed() {
        if (mPager != null && mPager.getCurrentItem() != 0) {
            openHome();
        } else {
            super.onBackPressed();
        }
    }
}