package com.samp.mobile.launcher.fragments;

import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.text.Editable;
import android.text.TextWatcher;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.ImageView;

import androidx.fragment.app.Fragment;

import com.joom.paranoid.Obfuscate;
import com.samp.mobile.R;
import com.samp.mobile.launcher.MainActivity;
import com.samp.mobile.launcher.config.Config;
import com.samp.mobile.launcher.util.ButtonAnimator;

import org.ini4j.Wini;

import java.io.File;
import java.io.IOException;

@Obfuscate
public class HomeFragment extends Fragment {

    private Wini mWini = null;

    @Override
    public View onCreateView(LayoutInflater inflater, ViewGroup container, Bundle savedInstanceState) {
        View view = inflater.inflate(R.layout.fragment_home, container, false);

        ((MainActivity) getActivity()).hideKeyboard(getActivity());

        // Ô nhập tên nhân vật ngay tại sảnh
        EditText homeNick = view.findViewById(R.id.home_nickname);
        if (homeNick != null) {
            File file = new File(requireActivity().getExternalFilesDir(null) + "/SAMP/settings.ini");
            if (file.exists()) {
                try {
                    mWini = new Wini(file);
                    String currentName = mWini.get("client", "name");
                    if (currentName != null) {
                        homeNick.setText(currentName);
                    }
                } catch (IOException e) {
                    e.printStackTrace();
                }
            }

            homeNick.addTextChangedListener(new TextWatcher() {
                @Override
                public void beforeTextChanged(CharSequence s, int start, int count, int after) {}

                @Override
                public void onTextChanged(CharSequence s, int start, int before, int count) {
                    if (file.exists() && mWini != null) {
                        try {
                            mWini.put("client", "name", s.toString());
                            mWini.store();
                        } catch (IOException e) {
                            e.printStackTrace();
                        }
                    }
                }

                @Override
                public void afterTextChanged(Editable s) {}
            });
        }

        ImageView yt_image = view.findViewById(R.id.youtube_logo);
        yt_image.setOnTouchListener(new ButtonAnimator(getContext(), yt_image));
        yt_image.setOnClickListener(v -> startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(Config.YOUTUBE_URL))));

        ImageView discord_image = view.findViewById(R.id.discord_logo);
        discord_image.setOnTouchListener(new ButtonAnimator(getContext(), discord_image));
        discord_image.setOnClickListener(v -> startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(Config.DISCORD_URL))));

        ImageView internet_logo = view.findViewById(R.id.internet_button);
        internet_logo.setOnTouchListener(new ButtonAnimator(getContext(), internet_logo));
        internet_logo.setOnClickListener(v -> startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(Config.WEBSITE_URL))));

        return view;
    }
}