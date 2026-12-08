package org.ssf2t.hdremix.dev;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.net.Uri;
import android.system.Os;
import android.util.AtomicFile;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.MessageDigest;
import java.util.Locale;
import java.util.Properties;
import org.json.JSONObject;

final class AndroidOnline {
    private static final String[] FIELDS = {"ProductId", "SandboxId", "DeploymentId", "ClientId", "ClientSecret"};
    private static final String[] ENVIRONMENT = {"PRODUCT_ID", "SANDBOX_ID", "DEPLOYMENT_ID", "CLIENT_ID", "CLIENT_SECRET"};
    private static File session;

    private AndroidOnline() {}

    static SharedPreferences choices(Context context) {
        return context.getSharedPreferences("marquee", Context.MODE_PRIVATE);
    }

    static Properties build(Context context) {
        Properties properties = new Properties();
        try (InputStream input = context.getAssets().open("marquee.properties")) {
            properties.load(input);
        } catch (IOException ignored) {}
        return properties;
    }

    private static File directory(Context context) {
        return new File(context.getFilesDir(), isLive(context) ? "online-live" : "online");
    }

    static boolean isLive(Context context) {
        return build(context).getProperty("eos.channel", "dev").equals("live");
    }

    private static File config(Context context) {
        return new File(directory(context), "eos-client.json");
    }

    static boolean configured(Context context) {
        return (isLive(context) || config(context).isFile()) && !build(context).getProperty("eos.bucket", "").isEmpty();
    }

    private static JSONObject validate(String text, Context context) throws Exception {
        JSONObject source = new JSONObject(text);
        for (String field : FIELDS) {
            String value = source.getString(field);
            String pattern = field.equals("ClientSecret") ? "[!-~]{1,256}" : "[A-Za-z0-9._:-]{1,256}";
            if (!value.matches(pattern)) throw new IOException("Invalid EOS configuration");
        }
        if (!source.getString("ProductId").matches("[A-Fa-f0-9]{32}") ||
            !source.getString("DeploymentId").matches("[A-Fa-f0-9]{32}")) {
            throw new IOException("Invalid EOS environment");
        }
        Properties build = build(context);
        String publicId = build.getProperty("eos.client", "");
        if (!publicId.equalsIgnoreCase(source.getString("ClientId"))) throw new IOException("Incompatible EOS client");
        byte[] digest = MessageDigest.getInstance("SHA-256").digest(
            source.getString("DeploymentId").toLowerCase(Locale.ROOT).getBytes(StandardCharsets.US_ASCII));
        StringBuilder deployment = new StringBuilder(64);
        for (byte value : digest) deployment.append(Character.forDigit((value >>> 4) & 15, 16))
            .append(Character.forDigit(value & 15, 16));
        if (!build.getProperty("eos.deployment_hash", "").contentEquals(deployment)) {
            throw new IOException("Incompatible EOS deployment");
        }
        return source;
    }

    static void importConfig(Context context, Uri uri) throws Exception {
        if (isLive(context)) throw new IOException("Live uses the bundled EOS client");
        byte[] bytes;
        try (InputStream input = context.getContentResolver().openInputStream(uri)) {
            bytes = readConfig(input);
        }
        String text = new String(bytes, StandardCharsets.UTF_8);
        if (text.startsWith("\ufeff")) text = text.substring(1);
        validate(text, context);
        if (!directory(context).isDirectory() && !directory(context).mkdirs()) throw new IOException("Storage unavailable");
        AtomicFile store = new AtomicFile(config(context));
        FileOutputStream output = store.startWrite();
        try {
            output.write(text.getBytes(StandardCharsets.UTF_8));
            store.finishWrite(output);
        } catch (IOException e) {
            store.failWrite(output);
            throw e;
        }
    }

    private static byte[] readConfig(InputStream input) throws IOException {
        if (input == null) throw new IOException("Configuration unavailable");
        java.io.ByteArrayOutputStream data = new java.io.ByteArrayOutputStream();
        byte[] buffer = new byte[4096];
        for (int count; (count = input.read(buffer)) != -1;) {
            if (data.size() + count > 16384) throw new IOException("Configuration too large");
            data.write(buffer, 0, count);
        }
        return data.toByteArray();
    }

    static boolean connect(Activity activity) {
        if (EosBridgeHost.isRunning()) return session != null;
        if (!configured(activity)) return false;
        try {
            byte[] bytes;
            try (InputStream input = isLive(activity) ? activity.getAssets().open("eos-live-client.json") :
                Files.newInputStream(config(activity).toPath())) {
                bytes = readConfig(input);
            }
            JSONObject client = validate(new String(bytes, StandardCharsets.UTF_8), activity);
            for (int i = 0; i < FIELDS.length; ++i) set("SSF2T_EOS_" + ENVIRONMENT[i], client.getString(FIELDS[i]));
            File account = new File(directory(activity), "account");
            File profile = new File(directory(activity), "profile");
            Files.createDirectories(account.toPath());
            Files.createDirectories(profile.toPath());
            File control = Files.createTempDirectory(activity.getCacheDir().toPath(), "eos-").toFile();
            File peer = new File(control, "peer");
            Files.createDirectory(peer.toPath());
            SharedPreferences prefs = choices(activity);
            set("SSF2T_EOS_LOGIN", "epic");
            set("SSF2T_EOS_LOBBY_ROLE", "guest");
            set("SSF2T_EOS_OPEN", "1");
            set("SSF2T_EOS_MENU", "casual");
            set("SSF2T_EOS_GUEST", "tu023");
            set("SSF2T_EOS_SCOPES", "friends,presence,country");
            set("SSF2T_EOS_PROVISION_MISSING_USERS", "1");
            set("SSF2T_EOS_ACCOUNT_DIR", account.getPath());
            set("SSF2T_EOS_ANDROID_DIR", activity.getFilesDir().getPath());
            set("SSF2T_EOS_MENU_CONTROL", control.getPath());
            set("SSF2T_EOS_MENU_PORT", "32302");
            set("SSF2T_EOS_GGPO_PORT", "32303");
            set("SSF2T_EOS_GGPO_BRIDGE", "32304");
            set("SSF2T_EOS_RANKED", "1");
            set("SSF2T_EOS_RANKED_UI", "1");
            set("SSF2T_EOS_TOURNAMENT_UI", "1");
            set("SSF2T_EOS_RANKED_LEDGER", new File(profile, "ranked-ledger.txt").getPath());
            set("SSF2T_EOS_VOICE", prefs.getBoolean("voice", true) ? "1" : "0");
            set("SSF2T_EOS_ROUTE", prefs.getString("route", "auto"));
            session = control;
            return EosBridgeHost.start(activity, new String[]{"32301", "32302", control.getPath(), peer.getPath(),
                build(activity).getProperty("eos.bucket")});
        } catch (Exception ignored) {
            session = null;
            return false;
        }
    }

    static void applyGameChoices(Context context) {
        SharedPreferences prefs = choices(context);
        try {
            set("SSF2T_NET_PROFILE", prefs.getString("profile_online", "competitive"));
            if (prefs.getBoolean("zero_delay", false) && "competitive".equals(prefs.getString("profile_online", "competitive"))) {
                set("SSF2T_INPUT_DELAY", "0");
            } else {
                Os.unsetenv("SSF2T_INPUT_DELAY");
            }
        } catch (Exception ignored) {}
    }

    static boolean connected() {
        return session != null && EosBridgeHost.isRunning() && new File(session, "menu-auth-ready").isFile();
    }

    static String account(Context context) {
        File identity = new File(directory(context), "account/account.txt");
        try {
            for (String line : Files.readAllLines(identity.toPath())) {
                if (line.startsWith("name=")) return line.substring(5);
            }
        } catch (IOException ignored) {}
        return "";
    }

    private static void set(String key, String value) throws Exception {
        Os.setenv(key, value, true);
    }
}
