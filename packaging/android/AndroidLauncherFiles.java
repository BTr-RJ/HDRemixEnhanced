package org.ssf2t.hdremix.dev;

import android.content.ContentResolver;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;

final class AndroidLauncherFiles {
    static final int MISSING = 0, READY = 1, NEEDS_UPDATE = 2, INVALID = 3;

    static {
        System.loadLibrary("c++_shared");
        System.loadLibrary("ssf2t_android_launcher");
    }

    interface InstallListener {
        void phase(String message);
        boolean progress(long done, long total);
    }

    static native String fighterStatus(String root, boolean[] ready, boolean diagnostics);
    static native boolean importFighter(String root,String path);
    static native String[] events(String root,String id);
    static native boolean edit(String root,String operation,String pack,int slot,String value,float volume,int begin,int end);
    static native String[] packs(String directory);
    static native String importPack(String directory, String file, String replace);
    static native boolean selectPack(String directory, String id, boolean enabled, float gain);
    static native void setLanguage(String language);
    static native String translate(String label);
    static native int check(String directory, android.content.res.AssetManager assets);
    static native String install(String directory, String game, String update, InstallListener listener);
    static native String verifiedDigest(String sums, String signature, String key, String apk);

    private AndroidLauncherFiles() {}

    static String name(ContentResolver resolver, Uri uri) {
        try (Cursor result = resolver.query(uri, new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (result != null && result.moveToFirst()) return result.getString(0);
        } catch (RuntimeException ignored) {
            // The document provider may have been removed.
        }
        return "";
    }

    static File stage(ContentResolver resolver, Uri uri, File directory) throws IOException {
        return stage(resolver, uri, directory, Long.MAX_VALUE);
    }

    static File stage(ContentResolver resolver, Uri uri, File directory, long max) throws IOException {
        if (uri == null) return null;
        File path = File.createTempFile("game-package-", ".tmp", directory);
        boolean complete = false;
        try (InputStream input = resolver.openInputStream(uri);
             FileOutputStream output = new FileOutputStream(path)) {
            if (input == null) throw new IOException("Document unavailable");
            byte[] buffer = new byte[128 * 1024];
            for (int count; (count = input.read(buffer)) != -1;) {
                if ((max -= count) < 0) throw new IOException("File too large");
                output.write(buffer, 0, count);
            }
            output.getFD().sync();
            complete = true;
            return path;
        } finally {
            if (!complete) path.delete();
        }
    }
}
