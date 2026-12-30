package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.os.Bundle;
import java.io.File;
import java.io.FileOutputStream;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;

/** Restore an explicitly hashed slot backup after native gameplay has exited. */
public final class SaveStateRestoreInstrumentation extends Instrumentation {
    private Bundle arguments;

    @Override public void onCreate(Bundle args) {
        super.onCreate(args);
        arguments = args == null ? new Bundle() : new Bundle(args);
        start();
    }

    private static String hash(byte[] bytes) throws Exception {
        StringBuilder result = new StringBuilder();
        for (byte value : MessageDigest.getInstance("SHA-256").digest(bytes))
            result.append(String.format(java.util.Locale.ROOT, "%02x", value & 255));
        return result.toString();
    }

    private static byte[] readBounded(File file) throws Exception {
        if (!file.isFile() || file.length() < 32 || file.length() > 16777216L)
            throw new java.io.IOException("Missing or oversized slot");
        return Files.readAllBytes(file.toPath());
    }

    @Override public void onStart() {
        Bundle result = new Bundle();
        File temporary = null;
        try {
            File[] tasks = new File("/proc/self/task").listFiles();
            if (tasks == null) throw new java.io.IOException("Cannot verify native exit");
            for (File task : tasks) {
                String name;
                try {
                    name = new String(Files.readAllBytes(new File(task, "comm").toPath()), "UTF-8").trim();
                } catch (java.nio.file.NoSuchFileException ended) { continue; }
                if (name.startsWith("XThread") || name.contains("MainXThread") ||
                        name.contains("SDLThread") || name.contains("GPUCommands"))
                    throw new java.io.IOException("Exit native gameplay before restoring test data");
            }
            String slot = arguments.getString("slot", "");
            String backup = arguments.getString("backup", "");
            String expected = arguments.getString("backup_sha256", "");
            String replaced = arguments.getString("replace_sha256", "");
            if (!slot.matches("[0-9]") || !backup.matches("v070-state-evidence-[0-9]+") ||
                    !expected.matches("[a-f0-9]{64}") || !replaced.matches("[a-f0-9]{64}"))
                throw new java.io.IOException("Explicit slot, backup and both hashes are required");
            File external = getTargetContext().getExternalFilesDir(null).getCanonicalFile();
            File source = new File(new File(external, backup), "slot-" + slot + ".hdrstate").getCanonicalFile();
            if (!source.toPath().startsWith(external.toPath())) throw new java.io.IOException("Invalid backup path");
            byte[] bytes = readBounded(source);
            if (!hash(bytes).equals(expected)) throw new java.io.IOException("Backup hash differs");
            File directory = new File(getTargetContext().getFilesDir(), "save_states").getCanonicalFile();
            File target = new File(directory, "slot-" + slot + ".hdrstate");
            if (!target.getCanonicalFile().getParentFile().equals(directory))
                throw new java.io.IOException("Invalid slot path");
            String current = hash(readBounded(target));
            if (!current.equals(expected)) {
                if (!current.equals(replaced)) throw new java.io.IOException("Slot changed since evidence capture");
                temporary = File.createTempFile("restore-slot-" + slot + "-", ".tmp", directory);
                try (FileOutputStream output = new FileOutputStream(temporary)) {
                    output.write(bytes);
                    output.getFD().sync();
                }
                Files.move(temporary.toPath(), target.toPath(),
                        StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
                temporary = null;
            }
            if (!hash(readBounded(target)).equals(expected)) throw new java.io.IOException("Restored slot differs");
            result.putString("stream", "Original slot " + slot + " restored and SHA-256 verified");
            finish(-1, result);
        } catch (Throwable error) {
            result.putString("stream", android.util.Log.getStackTraceString(error));
            finish(0, result);
        } finally {
            if (temporary != null) temporary.delete();
        }
    }
}
