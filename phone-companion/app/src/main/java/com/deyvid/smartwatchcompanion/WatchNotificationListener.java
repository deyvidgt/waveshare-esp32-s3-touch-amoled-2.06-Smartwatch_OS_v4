package com.deyvid.smartwatchcompanion;

import android.app.Notification;
import android.service.notification.NotificationListenerService;
import android.service.notification.StatusBarNotification;
import android.content.Intent;
import android.os.Build;
import android.util.Log;

public final class WatchNotificationListener extends NotificationListenerService {
    private static final String TAG = "WatchNotification";

    @Override
    public void onNotificationPosted(StatusBarNotification statusBarNotification) {
        Notification notification = statusBarNotification.getNotification();
        if (notification == null ||
                (notification.flags & Notification.FLAG_ONGOING_EVENT) != 0) {
            return;
        }

        CharSequence titleValue =
                notification.extras.getCharSequence(Notification.EXTRA_TITLE);
        CharSequence textValue =
                notification.extras.getCharSequence(Notification.EXTRA_TEXT);
        if ((titleValue == null || titleValue.length() == 0) &&
                (textValue == null || textValue.length() == 0)) {
            return;
        }

        String appName = statusBarNotification.getPackageName();
        try {
            appName = getPackageManager().getApplicationLabel(
                    getPackageManager().getApplicationInfo(
                            statusBarNotification.getPackageName(), 0)).toString();
        } catch (android.content.pm.PackageManager.NameNotFoundException exception) {
            Log.w(TAG, "Notification package label unavailable", exception);
        }

        String line = "NOTIF|" +
                WatchCompanionService.encodeField(appName, 45) + "|" +
                WatchCompanionService.encodeField(
                        titleValue == null ? "" : titleValue.toString(), 80) + "|" +
                WatchCompanionService.encodeField(
                        textValue == null ? "" : textValue.toString(), 130) + "\n";
        Intent intent = new Intent(this, WatchCompanionService.class);
        intent.setAction(WatchCompanionService.ACTION_SEND_LINE);
        intent.putExtra(WatchCompanionService.EXTRA_LINE, line);
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                startForegroundService(intent);
            } else {
                startService(intent);
            }
        } catch (IllegalStateException exception) {
            Log.e(TAG, "Could not deliver notification to the companion service", exception);
        }
    }
}
