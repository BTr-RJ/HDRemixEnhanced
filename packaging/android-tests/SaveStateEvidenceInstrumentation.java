package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.os.Bundle;
import java.io.*;
import java.nio.file.Files;
import java.security.MessageDigest;
import org.json.JSONObject;

/** Read-only inspection of the app's save slot after leaving gameplay.
 * Instrumentation restarts the target process; never use it to prove teardown.
 */
public final class SaveStateEvidenceInstrumentation extends Instrumentation {
    private String requestedSlot = "0";
    @Override public void onCreate(Bundle args) {
        super.onCreate(args);
        if (args != null) requestedSlot = args.getString("slot", "0");
        start();
    }
    @Override public void onStart() {
        Bundle result = new Bundle();
        try {
            if (!requestedSlot.matches("[0-9]")) throw new IOException("Slot must be 0 through 9");
            int slot = Integer.parseInt(requestedSlot);
            File root = getTargetContext().getFilesDir();
            File export = new File(getTargetContext().getExternalFilesDir(null),
                    "v070-state-evidence-" + System.currentTimeMillis());
            if (!export.mkdir()) throw new IOException("Cannot create evidence folder");
            File source = new File(root, "save_states/slot-" + slot + ".hdrstate");
            if (!source.isFile() || source.length() > 16777216L) throw new IOException("Missing or oversized test slot");
            byte[] bytes = Files.readAllBytes(source.toPath());
            Files.write(new File(export, source.getName()).toPath(), bytes);
            StringBuilder sha = new StringBuilder();
            for (byte b : MessageDigest.getInstance("SHA-256").digest(bytes)) sha.append(String.format("%02x", b & 255));
            File log = new File(root, "boot.log");
            if (log.isFile() && log.length() <= 10000000L) {
                try (BufferedReader reader = new BufferedReader(new InputStreamReader(new FileInputStream(log), "UTF-8"));
                     PrintWriter writer = new PrintWriter(new File(export, "save-state-events.log"), "UTF-8")) {
                    String line;
                    while ((line = reader.readLine()) != null) {
                        String lower = line.toLowerCase(java.util.Locale.ROOT);
                        if (lower.contains("token") || lower.contains("secret") ||
                            lower.contains("password") || lower.contains("credential")) continue;
                        if (line.contains("Save States:") || line.contains("Execution complete") ||
                            line.contains("Window closing") || line.contains("INDIRECT RINGBUFFER") ||
                            line.contains("EOS GGPO") || line.contains("spectator ") ||
                            line.contains("online session handoff") || line.contains("netplay disconnect")) writer.println(line);
                    }
                }
            }
            JSONObject report = new JSONObject();
            report.put("slot", slot);
            report.put("path", export.getAbsolutePath()); report.put("bytes", bytes.length);
            report.put("sha256", sha.toString()); report.put("pid", android.os.Process.myPid());
            result.putString("stream", report.toString()); finish(-1, result);
        } catch (Throwable error) {
            result.putString("stream", android.util.Log.getStackTraceString(error)); finish(0, result);
        }
    }
}
