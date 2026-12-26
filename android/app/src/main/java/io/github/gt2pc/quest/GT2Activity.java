package io.github.gt2pc.quest;
import android.app.NativeActivity;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.media.AudioManager;
import android.os.Bundle;
import android.os.IBinder;
import android.util.Log;
import java.io.File;
import java.io.RandomAccessFile;
import java.nio.channels.FileLock;

public final class GT2Activity extends NativeActivity {
    private static final String TAG = "GT2VR";
    private static final String LH_PLAYER_PACKAGE = "org.librehaptics.player.quest";
    private static final String LH_BIND_CLASS = "org.librehaptics.player.quest.LoomBindService";
    private static final String LH_BIND_ACTION = "org.librehaptics.player.quest.BIND_LOOM_SERVICE";
    private static final String LH_GAME_ID = "standalone-GT2VR";

    private RandomAccessFile saveGuard;
    private FileLock saveLock;
    private boolean loomServiceBound = false;

    private final ServiceConnection loomServiceConnection = new ServiceConnection() {
        @Override
        public void onServiceConnected(ComponentName name, IBinder service) {
            Log.i(TAG, "LibreHaptics :loom_service bound (OOM protection active)");
        }

        @Override
        public void onServiceDisconnected(ComponentName name) {
            Log.i(TAG, "LibreHaptics :loom_service disconnected");
        }

        @Override
        public void onBindingDied(ComponentName name) {
            Log.w(TAG, "LibreHaptics :loom_service binding died - rebinding");
            unbindLibreHapticsService();
            bindLibreHapticsService();
        }

        @Override
        public void onNullBinding(ComponentName name) {
            Log.w(TAG, "LibreHaptics :loom_service returned null binding");
            unbindLibreHapticsService();
        }
    };

    private void bindLibreHapticsService() {
        if (loomServiceBound) {
            return;
        }
        try {
            Intent intent = new Intent(LH_BIND_ACTION);
            intent.setComponent(new ComponentName(LH_PLAYER_PACKAGE, LH_BIND_CLASS));
            intent.setPackage(LH_PLAYER_PACKAGE);
            intent.putExtra("game_id", LH_GAME_ID);
            intent.putExtra("package_name", getPackageName());
            loomServiceBound = bindService(
                    intent,
                    loomServiceConnection,
                    Context.BIND_AUTO_CREATE | Context.BIND_IMPORTANT
            );
            if (loomServiceBound) {
                Log.i(TAG, "Requested binding to LibreHaptics Player Lite (:loom_service)");
            } else {
                try { unbindService(loomServiceConnection); } catch (Throwable ignored) { }
            }
        } catch (Throwable ignored) {
            // LibreHaptics Player Lite not installed or unavailable - continue gameplay normally
            loomServiceBound = false;
        }
    }

    private void unbindLibreHapticsService() {
        if (!loomServiceBound) {
            return;
        }
        try {
            unbindService(loomServiceConnection);
        } catch (Throwable ignored) {
            // Ignore unbind race on shutdown
        } finally {
            loomServiceBound = false;
        }
    }

    @Override public void onCreate(Bundle state) {
        try {
            saveGuard = new RandomAccessFile(new File(getFilesDir(), "save-transfer.lock"), "rw");
            saveLock = saveGuard.getChannel().tryLock();
            if (saveLock == null) throw new IllegalStateException("A save transfer is in progress. Try again when it finishes.");
        } catch (Exception e) { throw new IllegalStateException("Cannot lock game saves", e); }
        super.onCreate(state);
        setVolumeControlStream(AudioManager.STREAM_MUSIC);
        bindLibreHapticsService();
    }

    @Override protected void onStart() {
        super.onStart();
        bindLibreHapticsService();
    }

    @Override protected void onResume() {
        super.onResume();
        bindLibreHapticsService();
    }

    @Override public void onDestroy() {
        unbindLibreHapticsService();
        super.onDestroy();
        try { if (saveLock != null) saveLock.release(); if (saveGuard != null) saveGuard.close(); }
        catch (Exception ignored) { }
    }
}
