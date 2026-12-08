package org.ssf2t.hdremix.eostest;

import android.app.Activity;
import android.os.Bundle;
import android.util.Log;
import com.epicgames.mobile.eossdk.EOSSDK;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileWriter;
import java.io.InputStreamReader;
import java.util.ArrayList;
import java.util.List;

/**
 * Stand-alone host for the EOS P2P bridge. Reads files/eos-run.txt ("E KEY=VALUE" environment lines and
 * "A value" bridge arguments), runs the bridge on a worker thread and records the exit code in files/eos-result.txt.
 * The file is private to the app and is never echoed to logcat.
 */
public class EosTestActivity extends Activity {
    private static final String TAG = "SSF2T-EOS";

    static native int nativeRun(String[] environment, String[] arguments);

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        final File files = getFilesDir();
        final File config = new File(files, "eos-run.txt");
        final File result = new File(files, "eos-result.txt");
        result.delete();
        final List<String> environment = new ArrayList<>();
        final List<String> arguments = new ArrayList<>();
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(new FileInputStream(config), "UTF-8"))) {
            for (String line; (line = reader.readLine()) != null; ) {
                if (line.startsWith("E ")) environment.add(line.substring(2));
                else if (line.startsWith("A ")) arguments.add(line.substring(2));
            }
        } catch (Exception e) {
            Log.e(TAG, "missing eos-run.txt: " + e.getClass().getSimpleName());
            finish();
            return;
        }
        environment.add("SSF2T_EOS_ANDROID_DIR=" + files.getAbsolutePath());
        try {
            // EOSSDK.init logs through native code, so libEOSSDK must be loaded first.
            System.loadLibrary("c++_shared");
            System.loadLibrary("EOSSDK");
            EOSSDK.init(this);
            System.loadLibrary("ssf2t_eos_bridge");
        } catch (Throwable t) {
            Log.e(TAG, "EOS SDK load failed: " + t);
            write(result, "load-failed " + t.getClass().getSimpleName());
            finish();
            return;
        }
        new Thread(() -> {
            Log.i(TAG, "bridge started with " + arguments.size() + " arguments");
            int code = nativeRun(environment.toArray(new String[0]), arguments.toArray(new String[0]));
            Log.i(TAG, "bridge exited with " + code);
            write(result, "exit " + code);
        }, "eos-bridge").start();
    }

    private static void write(File file, String text) {
        try (FileWriter writer = new FileWriter(file)) {
            writer.write(text + "\n");
        } catch (Exception ignored) {
        }
    }
}
