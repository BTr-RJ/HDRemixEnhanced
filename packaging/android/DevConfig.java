package org.ssf2t.hdremix.dev;

import android.system.Os;
import android.util.Log;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.InputStreamReader;
import java.util.ArrayList;
import java.util.List;

/**
 * Developer-only configuration read from the app's private storage, so no secret or test switch is baked into the APK.
 * files/dev-env.txt: KEY=VALUE process environment (for example SSF2T_DEVELOPER, SSF2T_PHASE1B_DIR, SSF2T_EOS_*).
 * files/dev-args.txt: extra game arguments, one per line. Both are absent in a normal install.
 */
final class DevConfig {
    private static final String TAG = "SSF2T";

    private DevConfig() {}

    private static List<String> lines(File file) {
        final List<String> result = new ArrayList<>();
        if (!file.isFile()) {
            return result;
        }
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(new FileInputStream(file), "UTF-8"))) {
            for (String line; (line = reader.readLine()) != null; ) {
                if (!line.isEmpty()) {
                    result.add(line);
                }
            }
        } catch (Exception e) {
            Log.w(TAG, "cannot read " + file.getName() + ": " + e.getClass().getSimpleName());
        }
        return result;
    }

    static void applyEnvironment(File filesDir) {
        int applied = 0;
        for (String line : lines(new File(filesDir, "dev-env.txt"))) {
            int split = line.indexOf('=');
            if (split <= 0) {
                continue;
            }
            try {
                Os.setenv(line.substring(0, split), line.substring(split + 1), true);
                applied++;
            } catch (Exception e) {
                Log.w(TAG, "cannot set a developer environment value: " + e.getClass().getSimpleName());
            }
        }
        if (applied != 0) {
            Log.i(TAG, "Developer environment values applied: " + applied);  // names and values are never logged
        }
    }

    static List<String> extraArguments(File filesDir) {
        return lines(new File(filesDir, "dev-args.txt"));
    }
}
