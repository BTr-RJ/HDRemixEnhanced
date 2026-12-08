package org.ssf2t.hdremix.dev;

import android.app.Activity;
import android.util.Log;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.InputStreamReader;
import java.util.ArrayList;
import java.util.List;

/**
 * Developer-only host for the EOS P2P bridge inside the game process. Nothing starts unless
 * files/eos-bridge.txt exists in the app's private storage ("A value" lines are the bridge arguments).
 * EOS credentials and the bridge environment come from files/dev-env.txt, never from the APK.
 * The EOS Java classes are reached through reflection so the game still builds and runs without them.
 */
final class EosBridgeHost {
    private static final String TAG = "SSF2T-EOS";
    private static boolean initialized;
    private static boolean running;

    static native int nativeRun(String[] environment, String[] arguments);
    static native void nativeSetForeground(boolean foreground);

    private EosBridgeHost() {}

    static synchronized void startIfConfigured(Activity activity) {
        final File config = new File(activity.getFilesDir(), "eos-bridge.txt");
        if (!config.isFile()) {
            return;
        }
        final List<String> arguments = new ArrayList<>();
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(new FileInputStream(config), "UTF-8"))) {
            for (String line; (line = reader.readLine()) != null; ) {
                if (line.startsWith("A ")) {
                    arguments.add(line.substring(2));
                }
            }
        } catch (Exception e) {
            Log.e(TAG, "cannot read eos-bridge.txt: " + e.getClass().getSimpleName());
            return;
        }
        start(activity, arguments.toArray(new String[0]));
    }

    static synchronized boolean isRunning() {
        return running;
    }

    static synchronized boolean start(Activity activity, String[] arguments) {
        if (running) return true;
        try {
            // libEOSSDK must be loaded before EOSSDK.init, which logs through native code.
            System.loadLibrary("c++_shared");
            System.loadLibrary("EOSSDK");
            // EOSSDK.init takes the Activity (EOS SDK 1.20.0.3), not a Context.
            Class.forName("com.epicgames.mobile.eossdk.EOSSDK").getMethod("init", Activity.class).invoke(null, activity);
            System.loadLibrary("ssf2t_eos_bridge");
            initialized = true;
        } catch (Throwable t) {
            Log.e(TAG, "EOS SDK unavailable: " + t);
            return false;
        }
        running = true;
        new Thread(() -> {
            try {
                int code = nativeRun(new String[0], arguments);
                Log.i(TAG, "bridge exited with " + code);
            } finally {
                synchronized (EosBridgeHost.class) {
                    running = false;
                }
            }
        }, "eos-bridge").start();
        return true;
    }

    static synchronized void setForeground(boolean foreground) {
        if (initialized) nativeSetForeground(foreground);
    }
}
