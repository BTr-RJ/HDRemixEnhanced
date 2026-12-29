package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.os.Bundle;
import java.io.*;
import java.nio.file.Files;
import org.json.JSONObject;

/** Bounded private diagnostics, invoked only after native gameplay has exited.
 * Never used as evidence of teardown: instrumentation restarts the target.
 */
public final class NetplayEvidenceInstrumentation extends Instrumentation {
    private String mode;
    private long exported;
    private int files;
    @Override public void onCreate(Bundle args) {
        super.onCreate(args); mode = args.getString("mode", "export"); start();
    }
    private void copySamples(File source, File target) throws IOException {
        File[] entries = source.listFiles();
        if (entries == null) return;
        for (File entry : entries) {
            if (entry.isDirectory()) {
                copySamples(entry, new File(target, entry.getName()));
            } else if (entry.getName().matches("(?:desync-[0-9]+\\.bin|desync-ring-[0-9]+\\.txt|sample-[0-9]+\\.bin)")) {
                long size = entry.length();
                if (size > 1048576 || exported + size > 16777216) throw new IOException("Diagnostic export limit exceeded");
                if (!target.isDirectory() && !target.mkdirs()) throw new IOException("Cannot create diagnostic folder");
                File output = new File(target, entry.getName());
                Files.write(output.toPath(), Files.readAllBytes(entry.toPath()));
                exported += size; files++;
            }
        }
    }
    @Override public void onStart() {
        Bundle result = new Bundle();
        try {
            File root = getTargetContext().getFilesDir();
            JSONObject report = new JSONObject();
            if (mode.equals("export")) {
                File target = new File(getTargetContext().getExternalFilesDir(null), "v070-netplay-evidence-" + System.currentTimeMillis());
                if (!target.mkdir()) throw new IOException("Cannot create unique export");
                copySamples(new File(root, "online/sessions"), new File(target, "sessions"));
                File[] cached = getTargetContext().getCacheDir().listFiles();
                if (cached != null) for (File session : cached)
                    if (session.isDirectory() && session.getName().startsWith("eos-"))
                        copySamples(session, new File(target, session.getName()));
                report.put("path", target.getAbsolutePath()); report.put("bytes", exported); report.put("files", files);
            } else throw new IOException("Unknown diagnostic mode");
            result.putString("stream", report.toString()); finish(-1, result);
        } catch (Throwable error) {
            result.putString("stream", android.util.Log.getStackTraceString(error)); finish(0, result);
        }
    }
}
