package com.samp.mobile.launcher.util;

import android.content.Context;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.PackageManager.NameNotFoundException;
import android.content.pm.Signature;
import android.content.pm.SigningInfo;
import android.os.Build;

import com.joom.paranoid.Obfuscate;

import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;

@Obfuscate
public class SignatureChecker {
    // Thay bằng SHA-256 (chữ thường, bỏ dấu ':') của release keystore riêng khi phát hành
    private static final String EXPECTED_SIGNATURE =
            "d994a5eddcd6880b96223161ff90d7fb788edbec481351d4c01b6ea01366da50";

    public static boolean isSignatureValid(Context ctx, String packageName) {
        try {
            PackageInfo packageInfo = getPackageInfo(ctx, packageName);
            if (packageInfo == null) {
                return false;
            }
            String appSignature = getSignature(packageInfo);
            return appSignature != null && appSignature.equalsIgnoreCase(EXPECTED_SIGNATURE);
        } catch (NameNotFoundException | NoSuchAlgorithmException e) {
            return false;
        }
    }

    private static PackageInfo getPackageInfo(Context ctx, String packageName) throws NameNotFoundException {
        PackageManager pm = ctx.getPackageManager();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            return pm.getPackageInfo(packageName, PackageManager.GET_SIGNING_CERTIFICATES);
        }
        return pm.getPackageInfo(packageName, PackageManager.GET_SIGNATURES);
    }

    private static String getSignature(PackageInfo packageInfo) throws NoSuchAlgorithmException {
        Signature[] signatures = null;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            SigningInfo signingInfo = packageInfo.signingInfo;
            if (signingInfo != null) {
                signatures = signingInfo.hasMultipleSigners()
                        ? signingInfo.getApkContentsSigners()
                        : signingInfo.getSigningCertificateHistory();
            }
        } else {
            signatures = packageInfo.signatures;
        }

        if (signatures == null || signatures.length == 0) {
            return null;
        }

        MessageDigest md = MessageDigest.getInstance("SHA-256");
        byte[] digest = md.digest(signatures[0].toByteArray());
        return byteArrayToHexString(digest);
    }

    private static String byteArrayToHexString(byte[] array) {
        StringBuilder sb = new StringBuilder(array.length * 2);
        for (byte b : array) {
            sb.append(String.format("%02x", b));
        }
        return sb.toString();
    }
}