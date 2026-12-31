package org.ssf2t.hdremix.dev;

import android.content.Context;
import android.content.Intent;
import android.graphics.Color;
import android.hardware.input.InputManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.Trace;
import android.util.Log;
import android.view.Display;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.RelativeLayout;
import java.io.File;
import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

public final class MainActivity extends SDLActivity {
    // ADB-only experiment, never persisted and never changes the simulation clock.
    // 0/absent keeps the shipping 60-Hz policy; 60 and 120 request native modes.
    private static final String DIAGNOSTIC_REFRESH_HZ = "ssf2t_diag_refresh_hz";
    private static final int GAME_OUTPUT_WIDTH = 1280;
    private static final int GAME_OUTPUT_HEIGHT = 720;
    private TouchPad touchPad;
    private AndroidGameOptions gameOptions;
    private Button settingsButton;
    private InputManager inputManager;
    // Touch controls are hidden while a physical gamepad is connected.
    private final InputManager.InputDeviceListener deviceListener =
        new InputManager.InputDeviceListener() {
            @Override public void onInputDeviceAdded(int id) { updateTouchVisibility(); }
            @Override public void onInputDeviceRemoved(int id) { updateTouchVisibility(); }
            @Override public void onInputDeviceChanged(int id) { updateTouchVisibility(); }
        };


    static native void updateTouch(int buttons, boolean cancel);
    private static native int onlineTouch(float x, float y, boolean begin, boolean pressed);
    private static native boolean requestModalBack();
    static native void openSaveStates();
    private boolean modalBackHeld;

    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        // SDL consumes key events before Activity.onBackPressed is reached.
        // Let an open native dialog own both halves of Back, so release cannot
        // escape to the game or close the Activity after the dialog disappears.
        if (!mBrokenLibraries && event.getKeyCode() == KeyEvent.KEYCODE_BACK) {
            if (event.getAction() == KeyEvent.ACTION_DOWN) {
                if (event.getRepeatCount() == 0) modalBackHeld = requestModalBack();
                if (modalBackHeld) return true;
            } else if (event.getAction() == KeyEvent.ACTION_UP && modalBackHeld) {
                modalBackHeld = false;
                return true;
            }
        }
        return super.dispatchKeyEvent(event);
    }

    @Override public void onBackPressed() {
        if (mBrokenLibraries) {
            finish();
            return;
        }
        if (!requestModalBack()) super.onBackPressed();
    }

    public boolean openEpicFriendshipHelp(String url) {
        if (isFinishing()) return false;
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
            return true;
        } catch (android.content.ActivityNotFoundException unavailable) {
            return false;
        }
    }

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        SDLSurface surface = super.createSDLSurface(context);
        surface.getHolder().setFixedSize(GAME_OUTPUT_WIDTH, GAME_OUTPUT_HEIGHT);
        return surface;
    }

    @Override
    protected void onCreate(Bundle state) {
        gameOptions = new AndroidGameOptions(this);
        AndroidOnline.applyGameChoices(this);
        configureMarqueeGame();
        if (!AndroidOnline.isLive(this)) DevConfig.applyEnvironment(getFilesDir());
        super.onCreate(state);
        if (!AndroidOnline.isLive(this)) EosBridgeHost.startIfConfigured(this);
        if (mLayout != null) {
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            preferGameRefreshRate();
            mLayout.setBackgroundColor(Color.BLACK);
            SDLSurface gameSurface = mSurface;
            RelativeLayout.LayoutParams surfaceLayout = new RelativeLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
            surfaceLayout.addRule(RelativeLayout.CENTER_IN_PARENT);
            gameSurface.setLayoutParams(surfaceLayout);
            mLayout.addOnLayoutChangeListener((view, left, top, right, bottom,
                oldLeft, oldTop, oldRight, oldBottom) ->
                    fitGameSurface(gameSurface, right - left, bottom - top, stretchGameSurface));
            touchPad = new TouchPad(this);
            touchPad.setUiTouchTarget((x, y, begin, pressed) -> {
                int width = gameSurface.getWidth(), height = gameSurface.getHeight();
                if (width <= 0 || height <= 0) return TouchPad.UiTouchTarget.IGNORED;
                return onlineTouch((x - gameSurface.getLeft()) / width, (y - gameSurface.getTop()) / height,
                        begin, pressed);
            });
            mLayout.addView(touchPad,
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
            gameOptions.applyTouch(touchPad);
            addSettingsButton();
            inputManager = (InputManager) getSystemService(Context.INPUT_SERVICE);
            if (inputManager != null) {
                inputManager.registerInputDeviceListener(deviceListener, null);
            }
            updateTouchVisibility();
        }
    }

    private void configureMarqueeGame() {
        if (new File(getFilesDir(), "dev-args.txt").isFile()) return;
        android.content.SharedPreferences prefs = AndroidOnline.choices(this);
        stretchGameSurface = AndroidGameOptions.stretch(prefs);
        java.util.Map<String, ?> saved = prefs.getAll();
        try {
            for (String[] entry : new String[][]{
                {MarqueeActivity.GAME_LANGUAGE, "SSF2T_ANDROID_LANG"},
                {"audio_mute", "SSF2T_ANDROID_MUTE"},
                {"detailed_logging", "SSF2T_ANDROID_LOGS"},
                {"log_mode", "SSF2T_ANDROID_LOG_MODE"},
                {"skip_intro", "SSF2T_ANDROID_SKIP_INTRO"},
                {"enable_akuma", "SSF2T_ANDROID_AKUMA"},
                {"akuma_bug_fixes", "SSF2T_ANDROID_AKUMA_FIXES"},
                {"classic_arcade_colour", "SSF2T_ANDROID_PLAYER_CLASSIC"},
                {"cpu_palette", "SSF2T_ANDROID_CPU_PALETTE"},
                {"frame_counter", "SSF2T_ANDROID_FRAME_COUNTER"},
                {AndroidGameOptions.FIGHT_AREA, "SSF2T_ANDROID_FIGHT_AREA"},
                {"infinite_time", "SSF2T_ANDROID_TIME"},
                {"ultra", "SSF2T_ANDROID_ULTRA"},
                {"evil_ryu", "SSF2T_ANDROID_EVIL_RYU"},
                {"violent_ken", "SSF2T_ANDROID_VIOLENT_KEN"},
                {"show_ping", "SSF2T_ANDROID_PING"}}) {
                Object value = saved.get(entry[0]);
                if (value == null) android.system.Os.unsetenv(entry[1]);
                else android.system.Os.setenv(entry[1], value.toString(), true);
            }
            boolean online = prefs.getBoolean("online", true) && AndroidOnline.connect(this);
            if (prefs.contains(AndroidGameOptions.PRESENTATION)) {
                android.system.Os.setenv("SSF2T_ANDROID_LETTERBOX", Boolean.toString(!stretchGameSurface), true);
            } else {
                android.system.Os.unsetenv("SSF2T_ANDROID_LETTERBOX");
            }
            android.system.Os.setenv("SSF2T_ANDROID_ONLINE", Boolean.toString(online), true);
            android.system.Os.setenv("SSF2T_ANDROID_SOCIAL",
                online && getIntent().getBooleanExtra(MarqueeActivity.OPEN_SOCIAL, false) ? "1" : "0", true);
        } catch (android.system.ErrnoException ignored) {}
    }

    private void addSettingsButton() {
        Button settings = new Button(this);
        settingsButton = settings;
        settings.setText("\u2699");
        settings.setContentDescription("Android settings");
        settings.setFocusable(false);
        int target = Math.round(48f * getResources().getDisplayMetrics().density);
        RelativeLayout.LayoutParams position = new RelativeLayout.LayoutParams(target, target);
        position.addRule(RelativeLayout.ALIGN_PARENT_TOP);
        position.addRule(RelativeLayout.ALIGN_PARENT_RIGHT);
        settings.setOnApplyWindowInsetsListener((view, insets) -> {
            android.graphics.Insets safe = insets.getInsets(
                android.view.WindowInsets.Type.systemBars() | android.view.WindowInsets.Type.displayCutout());
            if (position.topMargin != safe.top || position.rightMargin != safe.right) {
                position.topMargin = safe.top;
                position.rightMargin = safe.right;
                view.setLayoutParams(position);
            }
            return insets;
        });
        settings.setOnClickListener(view -> gameOptions.show(this, () -> {
            gameOptions.applyTouch(touchPad);
            updateTouchVisibility();
        }));
        mLayout.addView(settings, position);
        settings.requestApplyInsets();
        settings.setVisibility(gameOptions.showSettingsIcon() ? View.VISIBLE : View.GONE);
    }

    private static boolean hasPhysicalGamepad() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (device == null || device.isVirtual()) {
                continue;
            }
            int sources = device.getSources();
            boolean pad = (sources & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                || (sources & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
            if (pad && device.hasKeys(KeyEvent.KEYCODE_BUTTON_A)[0]) {
                return true;
            }
        }
        return false;
    }

    private void updateTouchVisibility() {
        if (settingsButton != null) settingsButton.setVisibility(gameOptions.showSettingsIcon() ? View.VISIBLE : View.GONE);
        if (touchPad == null) {
            return;
        }
        int visibility = gameOptions.hideWithGamepad() && hasPhysicalGamepad() ? View.GONE : View.VISIBLE;
        if (touchPad.getVisibility() != visibility) {
            touchPad.cancelTouches();
            touchPad.setVisibility(visibility);
            Log.i("SSF2T", "Touch controls " + (visibility == View.GONE ? "hidden" : "shown"));
        }
    }

    @Override
    protected void onDestroy() {
        if (inputManager != null) {
            inputManager.unregisterInputDeviceListener(deviceListener);
        }
        super.onDestroy();
        // SDL may recreate the game in a fresh process after its previous main
        // returned. In that case the original launcher Activity is no longer
        // below us. Return to it only after SDL has completed its native main;
        // never conceal a pending teardown by opening a replacement Activity.
        if (isFinishing() && !mBrokenLibraries && mSDLMainFinished && mSDLThread == null) {
            Intent launcher = new Intent(this, MarqueeActivity.class);
            launcher.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
            startActivity(launcher);
        }
    }

    private void preferGameRefreshRate() {
        Display display = getDisplay();
        if (display == null) {
            return;
        }
        int diagnosticHz = getIntent().getIntExtra(DIAGNOSTIC_REFRESH_HZ, 0);
        if (diagnosticHz != 0 && diagnosticHz != 60 && diagnosticHz != 120) {
            Log.w("SSF2T", "Ignoring unsupported diagnostic refresh request " + diagnosticHz);
            diagnosticHz = 0;
        }
        float requestedHz = diagnosticHz == 0 ? 60f : diagnosticHz;
        Display.Mode current = display.getMode();
        for (Display.Mode mode : display.getSupportedModes()) {
            if (mode.getPhysicalWidth() == current.getPhysicalWidth()
                && mode.getPhysicalHeight() == current.getPhysicalHeight()
                && Math.abs(mode.getRefreshRate() - requestedHz) < 0.1f) {
                WindowManager.LayoutParams attributes = getWindow().getAttributes();
                attributes.preferredDisplayModeId = mode.getModeId();
                getWindow().setAttributes(attributes);
                Trace.setCounter("SSF2T::RequestedDisplayHz", (long) requestedHz);
                Log.i("SSF2T", "Refresh policy diagnostic=" + diagnosticHz
                    + " requested=" + requestedHz + " selected=" + mode.getRefreshRate()
                    + " modeId=" + mode.getModeId() + " native="
                    + mode.getPhysicalWidth() + "x" + mode.getPhysicalHeight());
                return;
            }
        }
        Log.w("SSF2T", "Native refresh mode unavailable: " + requestedHz);
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        preferGameRefreshRate();
    }

    @Override
    protected void onResume() {
        // Marquee can edit the layout while this paused SDL instance remains
        // alive. Refresh it before native execution resumes, including a
        // settings icon that the player enabled again from the launcher.
        if (gameOptions != null) {
            if (touchPad != null) gameOptions.applyTouch(touchPad);
            updateTouchVisibility();
        }
        super.onResume();
        EosBridgeHost.setForeground(true);
        preferGameRefreshRate();
    }

    private boolean stretchGameSurface;

    private static void fitGameSurface(SDLSurface surface, int availableWidth, int availableHeight, boolean stretch) {
        if (availableWidth <= 0 || availableHeight <= 0) {
            return;
        }
        int width = stretch ? availableWidth : Math.min(availableWidth, availableHeight * GAME_OUTPUT_WIDTH / GAME_OUTPUT_HEIGHT);
        int height = stretch ? availableHeight : Math.min(availableHeight, availableWidth * GAME_OUTPUT_HEIGHT / GAME_OUTPUT_WIDTH);
        ViewGroup.LayoutParams layout = surface.getLayoutParams();
        if (layout.width != width || layout.height != height) {
            layout.width = width;
            layout.height = height;
            surface.setLayoutParams(layout);
        }
    }

    @Override
    protected void onPause() {
        EosBridgeHost.setForeground(false);
        if (touchPad != null) {
            touchPad.cancelTouches();
        }
        super.onPause();
    }

    @Override
    public void onWindowFocusChanged(boolean focused) {
        if (!focused && touchPad != null) {
            touchPad.cancelTouches();
        }
        super.onWindowFocusChanged(focused);
    }

    @Override
    protected String[] getLibraries() {
        Log.i("SSF2T", "Loading SDL and ReXGlue native libraries");
        return new String[] {"c++_shared", "rexruntime", "ssf2t_hd_remix"};
    }

    @Override
    protected String[] getArguments() {
        File game = new File(getFilesDir(), "game");
        if (!game.isDirectory() && !game.mkdirs()) {
            Log.e("SSF2T", "Cannot create game directory " + game);
        }
        Log.i("SSF2T", "Game directory " + game
            + " xexReadable=" + new File(game, "default.xex").canRead()
            + " archiveReadable=" + new File(game, "flog_x360.fpg").canRead());
        java.util.List<String> arguments = new java.util.ArrayList<>(java.util.Arrays.asList(
            "--game_data_root=" + game.getAbsolutePath(),
            "--user_data_root=" + getFilesDir().getAbsolutePath(),
            "--log_file=" + ("off".equals(AndroidOnline.choices(this).getString("log_mode", "")) ? "/dev/null" : new File(getFilesDir(), "boot.log").getAbsolutePath()),
            "--gpu_plugin=xenos",
            "--vulkan_android_driver_dir=" + getApplicationInfo().nativeLibraryDir,
            "--vulkan_require_vertex_pipeline_stores_and_atomics=false",
            "--vulkan_require_fill_mode_non_solid=false",
            "--license_mask=1",
            "--mnk_mode=true",
            "--input_keyboard_own_user=false",
            "--ssf2t_skip_launcher=true",
            "--ssf2t_online_enabled=false",
            "--ssf2t_netplay_role=off"));
        gameOptions.appendGraphicsArguments(arguments);
        // The runtime keeps the first value of a repeated flag, so a developer value must replace the default.
        for (String extra : AndroidOnline.isLive(this) ? java.util.Collections.<String>emptyList() :
            DevConfig.extraArguments(getFilesDir())) {
            int split = extra.indexOf('=');
            if (split > 2) {
                final String prefix = extra.substring(0, split + 1);
                arguments.removeIf(existing -> existing.startsWith(prefix));
            }
            arguments.add(extra);
        }
        return arguments.toArray(new String[0]);
    }
}
