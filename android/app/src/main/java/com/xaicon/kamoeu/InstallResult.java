package com.xaicon.kamoeu;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.os.Build;

/**
 * Android's answers about KAMO's own update. Not exported: only the package installer, through the
 * PendingIntent KamoAndroid gives it, reaches this.
 */
public final class InstallResult extends BroadcastReceiver {
    @Override
    public void onReceive(Context context, Intent intent) {
        int id = intent.getIntExtra(PackageInstaller.EXTRA_SESSION_ID, -1);
        if (!KamoAndroid.waitingFor(id)) return;
        int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        switch (status) {
            case PackageInstaller.STATUS_PENDING_USER_ACTION:
                Intent confirm = confirmation(intent);
                if (confirm == null) {
                    KamoAndroid.answered(id, "Android refused the update");
                    return;
                }
                try {
                    context.startActivity(confirm.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                } catch (RuntimeException refused) {
                    KamoAndroid.answered(id, "Android refused the update");
                }
                return;
            case PackageInstaller.STATUS_SUCCESS:
                return;  // this process is about to end
            case PackageInstaller.STATUS_FAILURE_ABORTED:
                KamoAndroid.answered(id, "");
                return;
            case PackageInstaller.STATUS_FAILURE_CONFLICT:
                // Reinstalling would delete the saves, so this does not suggest it.
                KamoAndroid.answered(id, "signed with another key");
                return;
            case PackageInstaller.STATUS_FAILURE_INCOMPATIBLE:
                KamoAndroid.answered(id, "made for other devices");
                return;
            case PackageInstaller.STATUS_FAILURE_STORAGE:
                KamoAndroid.answered(id, "not enough space");
                return;
            default:
                String text = intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE);
                KamoAndroid.answered(id, text == null || text.isEmpty() ? "Android refused the update" : text);
        }
    }

    @SuppressWarnings("deprecation")
    private static Intent confirmation(Intent intent) {
        return Build.VERSION.SDK_INT >= 33
            ? intent.getParcelableExtra(Intent.EXTRA_INTENT, Intent.class)
            : (Intent) intent.getParcelableExtra(Intent.EXTRA_INTENT);
    }
}
