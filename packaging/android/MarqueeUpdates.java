package org.ssf2t.hdremix.dev;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;
import android.widget.Toast;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.Properties;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;
import org.json.JSONArray;
import org.json.JSONObject;

final class MarqueeUpdates {
    static final int SOURCES_REQUEST = 104;
    private static final String SUMS = "SHA256SUMS.txt", SIGNATURE = "SHA256SUMS.txt.sig";
    private static final long MAX_APK = 512L * 1024 * 1024;

    private static final class Release {
        final String tag, apk, notes;
        final URL directory;
        final MarqueeVersion version;

        Release(String tag, String apk, String notes, URL directory, MarqueeVersion version) {
            this.tag = tag;
            this.apk = apk;
            this.notes = notes.substring(0, Math.min(notes.length(), 4000));
            this.directory = directory;
            this.version = version;
        }
    }

    private final Activity activity;
    private final Consumer<String> change;
    private final ExecutorService io = Executors.newSingleThreadExecutor();
    private final Properties build;
    private Release release;
    private File pending;
    private boolean busy;
    private boolean updating;
    private int progress = -1;
    private int installSession = -1;

    MarqueeUpdates(Activity activity, Consumer<String> change) {
        this.activity = activity;
        this.change = change;
        build = AndroidOnline.build(activity);
    }

    boolean configured() {
        return build.getProperty("release.repository", "").matches("[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+") &&
            build.getProperty("release.key", "").matches("[0-9a-fA-F]{64}");
    }

    boolean available() { return release != null; }
    boolean busy() { return busy; }
    String availableVersion() { return release == null ? "" : release.tag; }
    String releaseNotes() { return release == null ? "" : release.notes; }
    int progress() { return progress; }
    boolean blocksPlay() {
        return updating || (installSession != -1 && activity.getPackageManager().getPackageInstaller()
            .getSessionInfo(installSession) != null);
    }

    String installedVersion() {
        try {
            return activity.getPackageManager().getPackageInfo(activity.getPackageName(), 0).versionName;
        } catch (PackageManager.NameNotFoundException e) {
            return "";
        }
    }

    String installedDisplayVersion() {
        String version = installedVersion();
        if (version.equals("0.65.0")) return "0.65";
        if (version.equals("0.64.0")) return "0.64";
        if (version.equals("0.63.0")) return "0.63";
        if (version.equals("0.62.0")) return "0.62";
        if (version.equals("0.61.0")) return "0.61";
        if (version.equals("0.60.0")) return "0.60";
        if (version.equals("0.55.0")) return "0.55";
        if (version.equals("0.54.0")) return "0.54";
        if (version.equals("0.53.0")) return "0.53";
        if (version.equals("0.52.0")) return "0.52";
        return version.equals("0.51.0") ? "0.51" : version;
    }

    void check() {
        if (!configured() || busy || blocksPlay()) return;
        busy = true;
        release = null;
        change.accept("Checking for updates...");
        io.execute(() -> {
            Release selected = null;
            String message;
            try {
                String repo = build.getProperty("release.repository");
                URL feed = new URL("https://api.github.com/repos/" + repo + "/releases?per_page=30");
                selected = selectRelease(readText(feed, 2 * 1024 * 1024), repo,
                    build.getProperty("release.channel", "stable"), installedVersion());
                message = selected == null ? "No Android update available." : "Update available";
            } catch (Exception e) {
                message = "Could not check for updates.";
            }
            Release next = selected;
            String status = message;
            activity.runOnUiThread(() -> {
                if (activity.isDestroyed()) return;
                release = next;
                busy = false;
                change.accept(status);
            });
        });
    }

    private static Release selectRelease(String json, String repo, String channel, String currentTag) throws Exception {
        MarqueeVersion installed = MarqueeVersion.parse(currentTag);
        if (installed == null) throw new IOException("Invalid installed version");
        Release best = null;
        JSONArray releases = new JSONArray(json);
        for (int i = 0; i < releases.length(); ++i) {
            JSONObject item = releases.getJSONObject(i);
            String tag = item.optString("tag_name");
            MarqueeVersion version = MarqueeVersion.parse(tag);
            boolean prerelease = item.optBoolean("prerelease");
            boolean publicBeta = tag.equals("v0.50") && prerelease && (channel.equals("beta") || channel.equals("dev"));
            if (item.optBoolean("draft") || version == null || (!publicBeta && !version.acceptedBy(channel, prerelease)) ||
                version.compareTo(installed) <= 0 || (best != null && version.compareTo(best.version) <= 0)) continue;
            JSONArray assets = item.optJSONArray("assets");
            String apk = "HDRemixEnhanced-" + (tag.startsWith("v") ? tag : "v" + tag) + "-android-arm64.apk";
            if (assets == null || !hasAsset(assets, apk) || !hasAsset(assets, SUMS) || !hasAsset(assets, SIGNATURE)) continue;
            URL directory = new URL("https://github.com/" + repo + "/releases/download/" + Uri.encode(tag) + "/");
            best = new Release(tag, apk, item.optString("body", ""), directory, version);
        }
        return best;
    }

    private static boolean hasAsset(JSONArray assets, String name) throws Exception {
        for (int i = 0; i < assets.length(); ++i) {
            if (name.equals(assets.getJSONObject(i).getString("name"))) return true;
        }
        return false;
    }

    void download() {
        if (release == null || busy || blocksPlay()) return;
        Release selected = release;
        URL directory = selected.directory;
        busy = true;
        updating = true;
        change.accept("Downloading signed update...");
        io.execute(() -> {
            File staged = null;
            try {
                String sums = readText(new URL(directory, SUMS), 512 * 1024);
                String sig = readText(new URL(directory, SIGNATURE), 1024);
                String expected = AndroidLauncherFiles.verifiedDigest(sums, sig, build.getProperty("release.key"), selected.apk);
                if (expected == null) throw new IOException("Invalid release signature");
                staged = File.createTempFile("android-update-", ".apk", activity.getCacheDir());
                MessageDigest hash = MessageDigest.getInstance("SHA-256");
                HttpURLConnection connection = request(new URL(directory, selected.apk));
                long length = connection.getContentLengthLong();
                try (InputStream in = connection.getInputStream(); FileOutputStream out = new FileOutputStream(staged)) {
                    byte[] buffer = new byte[128 * 1024];
                    long size = 0;
                    int reported = -10;
                    for (int count; (count = in.read(buffer)) != -1;) {
                        size += count;
                        if (size > MAX_APK || Thread.currentThread().isInterrupted()) throw new IOException("Invalid update size");
                        out.write(buffer, 0, count);
                        hash.update(buffer, 0, count);
                        if (length > 0) {
                            int percentage = (int)Math.min(100, size * 100 / length);
                            if (percentage >= reported + 10) {
                                reported = percentage;
                                activity.runOnUiThread(() -> {
                                    if (activity.isDestroyed()) return;
                                    progress = percentage;
                                    change.accept("Downloading signed update...");
                                });
                            }
                        }
                    }
                    out.getFD().sync();
                } finally {
                    connection.disconnect();
                }
                StringBuilder actual = new StringBuilder(64);
                for (byte value : hash.digest()) actual.append(Character.forDigit((value >>> 4) & 15, 16))
                    .append(Character.forDigit(value & 15, 16));
                if (!expected.contentEquals(actual)) throw new IOException("APK checksum mismatch");
                PackageManager pm = activity.getPackageManager();
                PackageInfo installed = pm.getPackageInfo(activity.getPackageName(), PackageManager.GET_SIGNING_CERTIFICATES);
                PackageInfo candidate = pm.getPackageArchiveInfo(staged.getPath(), PackageManager.GET_SIGNING_CERTIFICATES);
                MarqueeVersion candidateVersion = candidate == null ? null : MarqueeVersion.parse(candidate.versionName);
                if (candidate == null || !installed.packageName.equals(candidate.packageName) ||
                    candidateVersion == null || selected.version.compareTo(candidateVersion) != 0 ||
                    candidate.getLongVersionCode() <= installed.getLongVersionCode() || candidate.signingInfo == null ||
                    !java.util.Arrays.equals(candidate.signingInfo.getApkContentsSigners(),
                        installed.signingInfo.getApkContentsSigners())) throw new IOException("Incompatible APK");
                File ready = staged;
                staged = null;
                activity.runOnUiThread(() -> {
                    if (activity.isDestroyed()) { ready.delete(); return; }
                    if (pending != null) pending.delete();
                    pending = ready;
                    busy = false;
                    progress = -1;
                    if (activity.getPackageManager().canRequestPackageInstalls()) installIfAllowed();
                    else {
                        change.accept("Allow Android installation to continue.");
                        activity.startActivityForResult(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                            Uri.parse("package:" + activity.getPackageName())), SOURCES_REQUEST);
                    }
                });
            } catch (Exception e) {
                activity.runOnUiThread(() -> {
                    if (activity.isDestroyed()) return;
                    busy = false;
                    updating = false;
                    progress = -1;
                    change.accept("Update could not be verified or downloaded.");
                });
            } finally {
                if (staged != null) staged.delete();
            }
        });
    }

    void installIfAllowed() {
        if (pending == null) return;
        if (!activity.getPackageManager().canRequestPackageInstalls()) {
            pending.delete();
            pending = null;
            updating = false;
            change.accept("Android installation permission was not granted.");
            return;
        }
        File ready = pending;
        pending = null;
        busy = true;
        change.accept("Preparing Android installer...");
        io.execute(() -> {
            PackageInstaller installer = activity.getPackageManager().getPackageInstaller();
            int id = -1;
            boolean committed = false;
            try {
                PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
                params.setAppPackageName(activity.getPackageName());
                if (Build.VERSION.SDK_INT >= 31) params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_REQUIRED);
                id = installer.createSession(params);
                try (PackageInstaller.Session session = installer.openSession(id);
                     InputStream input = new FileInputStream(ready)) {
                    try (java.io.OutputStream out = session.openWrite("base.apk", 0, ready.length())) {
                        byte[] buffer = new byte[128 * 1024];
                        for (int count; (count = input.read(buffer)) != -1;) out.write(buffer, 0, count);
                        session.fsync(out);
                    }
                    Intent result = new Intent(activity, UpdateResult.class);
                    PendingIntent callback = PendingIntent.getBroadcast(activity, id, result,
                        PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE);
                    session.commit(callback.getIntentSender());
                    committed = true;
                }
            } catch (Exception e) {
                if (id != -1 && !committed) installer.abandonSession(id);
            } finally {
                ready.delete();
            }
            boolean sent = committed;
            int session = id;
            activity.runOnUiThread(() -> {
                if (activity.isDestroyed()) return;
                busy = false;
                updating = false;
                installSession = sent ? session : -1;
                change.accept(sent ? "Confirm the update in Android." : "Could not start Android installer.");
            });
        });
    }

    void close() {
        io.shutdownNow();
        if (pending != null) pending.delete();
    }

    private static HttpURLConnection request(URL url) throws IOException {
        for (int redirects = 0; redirects < 6; ++redirects) {
            if (!"https".equals(url.getProtocol())) throw new IOException("HTTPS required");
            HttpURLConnection connection = (HttpURLConnection) url.openConnection();
            connection.setConnectTimeout(8000);
            connection.setReadTimeout(12000);
            connection.setInstanceFollowRedirects(false);
            connection.setRequestProperty("User-Agent", "HDRemixEnhanced-Android");
            int status = connection.getResponseCode();
            if (status == 200) return connection;
            String location = connection.getHeaderField("Location");
            connection.disconnect();
            if (status < 300 || status >= 400 || location == null) throw new IOException("Update unavailable");
            url = new URL(url, location);
        }
        throw new IOException("Too many redirects");
    }

    private static String readText(URL url, int limit) throws IOException {
        HttpURLConnection connection = request(url);
        try (InputStream in = connection.getInputStream()) {
            ByteArrayOutputStream data = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            for (int read; (read = in.read(buffer)) != -1;) {
                if (data.size() + read > limit) throw new IOException("Response too large");
                data.write(buffer, 0, read);
            }
            return new String(data.toByteArray(), StandardCharsets.UTF_8);
        } finally {
            connection.disconnect();
        }
    }

    public static final class UpdateResult extends BroadcastReceiver {
        @Override public void onReceive(Context context, Intent result) {
            int status = result.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
            if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                Intent approval = result.getParcelableExtra(Intent.EXTRA_INTENT);
                if (approval != null) {
                    approval.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                    context.startActivity(approval);
                }
            } else if (status != PackageInstaller.STATUS_SUCCESS) {
                AndroidLauncherFiles.setLanguage(AndroidOnline.choices(context).getString("launcher_language", "en-US"));
                Toast.makeText(context, AndroidLauncherFiles.translate("Android did not install the update."),
                    Toast.LENGTH_SHORT).show();
            }
        }
    }
}
