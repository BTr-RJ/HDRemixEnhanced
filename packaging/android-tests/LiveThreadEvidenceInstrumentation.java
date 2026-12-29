package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.os.Bundle;
import java.io.*;
import java.nio.file.Files;
import java.util.Map;
import org.json.JSONObject;

/** Private QA only. Use am instrument --no-restart and compare the PID.
 * Exports bounded diagnostics from this application, without altering its data.
 */
public final class LiveThreadEvidenceInstrumentation extends Instrumentation {
    private static native String nativeThreadFrames(int tid);
    private int expectedPid;
    @Override public void onCreate(Bundle args) {
        super.onCreate(args);
        expectedPid = Integer.parseInt(args.getString("expected_pid", "0"));
        start();
    }
    @Override public void onStart() {
        Bundle result = new Bundle();
        try {
            int pid = android.os.Process.myPid();
            if (pid != expectedPid) throw new IOException("Target process restarted");
            File export = new File(getTargetContext().getExternalFilesDir(null),
                    "v070-live-evidence-" + System.currentTimeMillis());
            if (!export.mkdir()) throw new IOException("Cannot create evidence folder");
            File source = new File(getTargetContext().getFilesDir(), "boot.log");
            if (source.isFile() && source.length() <= 10000000L) {
                try (BufferedReader reader = new BufferedReader(new InputStreamReader(new FileInputStream(source), "UTF-8"));
                     PrintWriter writer = new PrintWriter(new File(export, "boot-filtered.log"), "UTF-8")) {
                    String line;
                    while ((line = reader.readLine()) != null) {
                        String lower = line.toLowerCase(java.util.Locale.ROOT);
                        if (lower.contains("token") || lower.contains("secret") || lower.contains("password") ||
                            lower.contains("credential") || lower.contains("authorization")) continue;
                        writer.println(line);
                    }
                }
            }
            try (PrintWriter writer = new PrintWriter(new File(export, "threads.txt"), "UTF-8")) {
                for (Map.Entry<Thread, StackTraceElement[]> entry : Thread.getAllStackTraces().entrySet()) {
                    writer.println(entry.getKey().getName() + " " + entry.getKey().getState());
                    for (StackTraceElement frame : entry.getValue()) writer.println("  " + frame);
                }
                File[] tasks = new File("/proc/self/task").listFiles();
                if (tasks != null) for (File task : tasks) {
                    writer.println("task " + task.getName());
                    for (String name : new String[]{"comm", "wchan", "stat"}) {
                        try { writer.println(name + ": " + new String(Files.readAllBytes(new File(task, name).toPath()), "UTF-8")); }
                        catch (IOException error) { writer.println(name + ": unavailable"); }
                    }
                }
            }
            JSONObject report = new JSONObject();
            report.put("pid", pid); report.put("path", export.getAbsolutePath());
            Files.write(new File(export, "maps.txt").toPath(), Files.readAllBytes(new File("/proc/self/maps").toPath()));
            System.loadLibrary("touchobserver");
            try (PrintWriter writer = new PrintWriter(new File(export, "native-frames.txt"), "UTF-8")) {
                File[] tasks = new File("/proc/self/task").listFiles();
                if (tasks != null) for (File task : tasks) {
                    String name = new String(Files.readAllBytes(new File(task, "comm").toPath()), "UTF-8");
                    if (name.contains("XThread") || name.contains("SDL") || name.contains("GPU") || name.contains("Audio") || name.contains("Vulkan") || name.contains("eos-bridge")) {
                        writer.println(task.getName() + " " + name);
                        writer.println(nativeThreadFrames(Integer.parseInt(task.getName())));
                    }
                }
            }
            result.putString("stream", report.toString()); finish(-1, result);
        } catch (Throwable error) {
            result.putString("stream", android.util.Log.getStackTraceString(error)); finish(0, result);
        }
    }
}
