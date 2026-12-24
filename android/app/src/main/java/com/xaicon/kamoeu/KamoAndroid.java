package com.xaicon.kamoeu;

import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.net.ConnectivityManager;
import android.os.Build;
import android.util.Log;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;

/**
 * What KAMO's updater needs from Android. Called from libmain.so by name
 * (recomp/src/kamo_android.cpp): keep both sides in step.
 */
public final class KamoAndroid {
    private KamoAndroid() {}

    /** One HTTPS GET, read piece by piece. Its problems are texts, not exceptions. */
    public static final class Download {
        public String error = "";
        public long length = -1;
        private HttpURLConnection connection;
        private InputStream input;

        /** The bytes read, -1 at the end, -2 when the connection broke. */
        public int read(byte[] buffer) {
            try {
                return input.read(buffer);
            } catch (IOException broken) {
                return -2;
            }
        }

        public void close() {
            if (connection != null) connection.disconnect();
        }
    }

    public static Download open(String url) {
        Download download = new Download();
        try {
            HttpURLConnection connection = (HttpURLConnection) new URL(url).openConnection();
            download.connection = connection;
            connection.setConnectTimeout(5000);
            connection.setReadTimeout(15000);
            connection.setRequestProperty("User-Agent", "KAMO-updater");
            connection.setRequestProperty("Accept", "application/vnd.github+json");
            connection.setRequestProperty("Accept-Encoding", "identity");  // keeps the length known
            int status = connection.getResponseCode();
            if (status != HttpURLConnection.HTTP_OK) {
                download.error = "server answered " + status;
                return download;
            }
            download.length = connection.getContentLengthLong();
            download.input = connection.getInputStream();
        } catch (IOException | RuntimeException offline) {
            Log.w("KAMO", "cannot open " + url, offline);
            download.error = "no connection";
        }
        return download;
    }

    public static String sha256(String path) {
        try (InputStream input = new FileInputStream(path)) {
            MessageDigest digest = MessageDigest.getInstance("SHA-256");
            byte[] buffer = new byte[1 << 16];
            for (int count; (count = input.read(buffer)) >= 0; ) digest.update(buffer, 0, count);
            StringBuilder hex = new StringBuilder();
            for (byte b : digest.digest()) {
                hex.append(Character.forDigit((b >> 4) & 15, 16)).append(Character.forDigit(b & 15, 16));
            }
            return hex.toString();
        } catch (IOException | NoSuchAlgorithmException unreadable) {
            return "";
        }
    }

    public static boolean metered(Context context) {
        ConnectivityManager manager = context.getSystemService(ConnectivityManager.class);
        return manager == null || manager.isActiveNetworkMetered();
    }

    // ---- installing ----------------------------------------------------------------------

    private static final int NO_SESSION = -1;
    private static int session = NO_SESSION;
    private static String answer;

    /** null while Android has not answered, "" when the player said no, otherwise the problem. */
    public static synchronized String installAnswer() {
        return answer;
    }

    /** What InstallResult heard; an earlier update's late answer does not count. */
    static synchronized void answered(int id, String text) {
        if (id != session) return;
        session = NO_SESSION;
        answer = text;
    }

    static synchronized boolean waitingFor(int id) {
        return id == session;
    }

    public static synchronized void resetInstall(Context context) {
        abandonInstall(context);
        answer = null;
    }

    public static synchronized void abandonInstall(Context context) {
        int id = session;
        session = NO_SESSION;
        if (id == NO_SESSION) return;
        try {
            context.getPackageManager().getPackageInstaller().abandonSession(id);
        } catch (RuntimeException alreadyGone) {
            // It ended by itself in the meantime.
        }
    }

    /** Copies the APK into an install session; Android then asks the player (InstallResult). */
    public static void install(Context context, String path) {
        PackageInstaller installer = context.getPackageManager().getPackageInstaller();
        int id = NO_SESSION;
        try {
            File apk = new File(path);
            PackageInstaller.SessionParams params =
                new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            // Only ever this app: Android refuses the session for any other package.
            params.setAppPackageName(context.getPackageName());
            params.setSize(apk.length());
            id = installer.createSession(params);
            synchronized (KamoAndroid.class) {
                session = id;
            }
            try (PackageInstaller.Session target = installer.openSession(id)) {
                try (InputStream input = new FileInputStream(apk);
                     OutputStream output = target.openWrite("KAMO-EU.apk", 0, apk.length())) {
                    byte[] buffer = new byte[1 << 16];
                    for (int count; (count = input.read(buffer)) >= 0; ) output.write(buffer, 0, count);
                    target.fsync(output);
                }
                // Android fills in the result, so from Android 12 on it must be allowed to.
                int flags = PendingIntent.FLAG_UPDATE_CURRENT;
                if (Build.VERSION.SDK_INT >= 31) flags |= PendingIntent.FLAG_MUTABLE;
                Intent result = new Intent(context, InstallResult.class);
                target.commit(PendingIntent.getBroadcast(context, id, result, flags).getIntentSender());
            }
        } catch (IOException | RuntimeException problem) {
            String text = problem.getMessage();
            synchronized (KamoAndroid.class) {
                if (id != NO_SESSION && id != session) return;  // given up meanwhile
                abandonInstall(context);
                answer = text == null || text.isEmpty() ? "Android refused the update" : text;
            }
        }
    }
}
