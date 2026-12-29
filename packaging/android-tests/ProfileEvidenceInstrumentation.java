package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.os.Bundle;
import java.io.*;
import java.security.MessageDigest;
import java.util.*;
import org.json.*;

/** Read-only hashes for signed-update preservation; never exports private contents. */
public final class ProfileEvidenceInstrumentation extends Instrumentation {
    private long total;
    private final TreeMap<String, JSONObject> files = new TreeMap<>();
    @Override public void onCreate(Bundle args) { super.onCreate(args); start(); }
    private void scan(File base, File path, String prefix) throws Exception {
        String relative = base.toPath().relativize(path.toPath()).toString().replace('\\', '/');
        if (path.isDirectory() && (path.getName().equals("logs") || path.getName().equals("cache") ||
                path.getName().equals("code_cache"))) return;
        if (!path.getCanonicalFile().toPath().startsWith(base.getCanonicalFile().toPath()))
            throw new IOException("Path escaped app data");
        if (path.isDirectory()) {
            File[] children = path.listFiles();
            if (children == null) throw new IOException("Cannot list app data");
            for (File child : children) scan(base, child, prefix);
            return;
        }
        if (!path.isFile() || path.getName().endsWith(".log") || path.getName().endsWith(".lock")) return;
        total += path.length();
        if (total > 4L * 1024 * 1024 * 1024 || files.size() >= 4096) throw new IOException("Inventory bound exceeded");
        MessageDigest digest = MessageDigest.getInstance("SHA-256");
        byte[] buffer = new byte[65536];
        try (InputStream input = new FileInputStream(path)) {
            int count;
            while ((count = input.read(buffer)) != -1) digest.update(buffer, 0, count);
        }
        StringBuilder hex = new StringBuilder();
        for (byte b : digest.digest()) hex.append(String.format("%02x", b & 255));
        JSONObject row = new JSONObject();
        row.put("bytes", path.length()); row.put("sha256", hex.toString());
        files.put(prefix + relative, row);
    }
    @Override public void onStart() {
        Bundle result = new Bundle();
        try {
            File root = getTargetContext().getFilesDir();
            scan(root, root, "files/");
            File preferences = new File(root.getParentFile(), "shared_prefs");
            if (preferences.isDirectory()) scan(preferences, preferences, "shared_prefs/");
            JSONObject report = new JSONObject();
            for (Map.Entry<String, JSONObject> entry : files.entrySet()) report.put(entry.getKey(), entry.getValue());
            File target = new File(getTargetContext().getExternalFilesDir(null),
                    "v070-profile-hashes-" + System.currentTimeMillis() + ".json");
            try (Writer writer = new OutputStreamWriter(new FileOutputStream(target), "UTF-8")) {
                writer.write(report.toString(2));
            }
            result.putString("stream", "Read-only profile inventory: " + files.size() + " files, " + total + " bytes; " + target);
            finish(-1, result);
        } catch (Throwable error) {
            result.putString("stream", android.util.Log.getStackTraceString(error)); finish(0, result);
        }
    }
}
