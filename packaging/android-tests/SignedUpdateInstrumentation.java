package org.ssf2t.hdremix.touchtest;

import android.app.Activity;
import android.app.Instrumentation;
import android.content.Intent;
import android.os.Bundle;
import java.io.*;
import java.lang.reflect.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.function.Consumer;

/** Real installed updater and PackageInstaller; replaces only HTTPS transport with signed fixtures. */
public final class SignedUpdateInstrumentation extends Instrumentation {
    private File fixture;
    private volatile Object updater;
    private volatile Throwable failure;
    private boolean cleanup;
    private boolean restoreNetwork;
    private void append(String line) {
        try (FileOutputStream out = new FileOutputStream(new File(fixture, "flow.log"), true)) {
            out.write((System.currentTimeMillis() + " " + line + "\n").getBytes(StandardCharsets.UTF_8));
            out.getFD().sync();
        } catch (IOException e) { throw new RuntimeException(e); }
    }
    private static Object get(Object target, String name) throws Exception {
        Field field = target.getClass().getDeclaredField(name); field.setAccessible(true); return field.get(target);
    }
    @Override public void onCreate(Bundle args) {
        super.onCreate(args);
        cleanup = "cleanup-fixture".equals(args.getString("mode"));
        restoreNetwork = "restore-qa-network".equals(args.getString("mode"));
        fixture = new File(getTargetContext().getExternalFilesDir(null), "v070-signed-updater-fixture");
        if (!cleanup && !restoreNetwork && (!fixture.isDirectory() || new File(fixture, "flow.log").exists())) throw new AssertionError("Fresh fixture required");
        start();
    }
    @Override public void onStart() {
        try {
            if (restoreNetwork) {
                android.content.SharedPreferences prefs=getTargetContext().getSharedPreferences("marquee",0);
                if(!"high-latency".equals(prefs.getString("profile_online","")) || !"relay".equals(prefs.getString("route","")))
                    throw new AssertionError("QA High Latency/Relay setup changed; preserve current preferences");
                if(!prefs.edit().putString("profile_online","competitive").putString("route","auto").commit())
                    throw new IOException("QA preference restoration failed");
                Bundle result=new Bundle();result.putString("stream","PASS restored only QA connection profile high-latency -> competitive and route relay -> auto; zero delay, ping, controls and other preferences unchanged\n");finish(-1,result);return;
            }
            if (cleanup) {
                File pack = new File(getTargetContext().getFilesDir(), "custom_music/packs/v070-update-fixture");
                String[] names = {"silence.wav", "soundtrack.toml"};
                String[] expected = {"0a8f76d89c709043814cb74f331a4578d17ff61256303bd0019a263d053f86e8", "1cd944efa9cc8602794f4d91eef1357708dbca092703542d0d320624fc5f7acc"};
                File[] contents = pack.listFiles();
                if (contents == null || contents.length != 2) throw new AssertionError("Unexpected fixture pack content");
                for (int i=0;i<names.length;++i) {
                    File file = new File(pack,names[i]);
                    byte[] digest = java.security.MessageDigest.getInstance("SHA-256").digest(Files.readAllBytes(file.toPath()));
                    StringBuilder hex = new StringBuilder();for(byte b:digest)hex.append(String.format("%02x",b&255));
                    if (!expected[i].equals(hex.toString())) throw new AssertionError("Fixture was modified; preserve it");
                }
                for (String name:names) if(!new File(pack,name).delete())throw new IOException("Fixture cleanup failed");
                if(!pack.delete())throw new IOException("Fixture directory not empty");
                android.content.SharedPreferences prefs=getTargetContext().getSharedPreferences("marquee",0);
                org.json.JSONObject summary=new org.json.JSONObject();
                for(String name:new String[]{"profile_online","route","zero_delay","show_ping"})
                    summary.put(name,prefs.contains(name)?prefs.getAll().get(name):org.json.JSONObject.NULL);
                Bundle result=new Bundle();result.putString("stream","PASS removed only the two hash-verified inactive fixture files; network preferences unchanged: "+summary+"\n");finish(-1,result);return;
            }
            if (getTargetContext().getPackageManager().getPackageInfo(getTargetContext().getPackageName(), 0).getLongVersionCode() != 65000)
                throw new AssertionError("Official 65000 baseline required");
            ClassLoader loader = getTargetContext().getClassLoader();
            Class<?> activityClass = loader.loadClass("org.ssf2t.hdremix.dev.MarqueeActivity");
            Intent intent = new Intent(getTargetContext(), activityClass).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            Activity activity = startActivitySync(intent);
            runOnMainSync(() -> {
                try {
                    Class<?> type = loader.loadClass("org.ssf2t.hdremix.dev.MarqueeUpdates");
                    Method select = type.getDeclaredMethod("selectRelease", String.class, String.class, String.class, String.class);
                    select.setAccessible(true);
                    String feed = new String(Files.readAllBytes(new File(fixture, "feed.json").toPath()), StandardCharsets.UTF_8);
                    Object selected = select.invoke(null, feed, "BTr-RJ/HDRemixEnhanced", "beta", "0.65.0");
                    if (selected == null || !"v0.70.0".equals(get(selected, "tag"))) throw new AssertionError("Production release selection failed");
                    URL base = new URL(null, "https://github.com/BTr-RJ/HDRemixEnhanced/releases/download/v0.70.0/", new URLStreamHandler() {
                        @Override protected URLConnection openConnection(URL url) throws IOException {
                            String name = url.getPath().substring(url.getPath().lastIndexOf('/') + 1);
                            if (!name.equals("SHA256SUMS.txt") && !name.equals("SHA256SUMS.txt.sig") &&
                                !name.equals("HDRemixEnhanced-v0.70.0-android-arm64.apk")) throw new IOException("Unexpected fixture request");
                            File file = new File(fixture, name);
                            append("transport " + name + " bytes=" + file.length());
                            return new HttpURLConnection(url) {
                                @Override public int getResponseCode() { return 200; }
                                @Override public long getContentLengthLong() { return file.length(); }
                                @Override public InputStream getInputStream() throws IOException { return new BufferedInputStream(new FileInputStream(file)); }
                                @Override public void connect() {}
                                @Override public void disconnect() {}
                                @Override public boolean usingProxy() { return false; }
                            };
                        }
                    });
                    Constructor<?> release = selected.getClass().getDeclaredConstructors()[0]; release.setAccessible(true);
                    Object local = release.newInstance(get(selected, "tag"), get(selected, "apk"), get(selected, "notes"), base, get(selected, "version"));
                    Constructor<?> ctor = type.getDeclaredConstructor(Activity.class, Consumer.class); ctor.setAccessible(true);
                    updater = ctor.newInstance(activity, (Consumer<String>) this::append);
                    Field field = type.getDeclaredField("release");field.setAccessible(true);field.set(updater, local);
                    append("production release selected; current versionCode=65000; signature/checksum/package/certificate checks unchanged");
                    Method download = type.getDeclaredMethod("download");download.setAccessible(true);download.invoke(updater);
                } catch (Throwable e) { failure = e; }
            });
            long deadline = System.currentTimeMillis() + 90000;
            while (failure == null && System.currentTimeMillis() < deadline) {
                if (updater != null && ((Integer)get(updater, "installSession")) >= 0) {
                    append("production PackageInstaller session=" + get(updater, "installSession"));
                    Bundle result = new Bundle();result.putString("stream", "PASS verified production updater committed Android session; system confirmation remains required\n");finish(-1, result);return;
                }
                Thread.sleep(100);
            }
            if (failure != null) throw new RuntimeException(failure);
            throw new AssertionError("No production installer session within bounded observation; inspect flow.log and Android permission UI");
        } catch (Throwable e) {
            append("FAIL " + android.util.Log.getStackTraceString(e));
            Bundle result = new Bundle();result.putString("stream", android.util.Log.getStackTraceString(e));finish(0, result);
        }
    }
}
