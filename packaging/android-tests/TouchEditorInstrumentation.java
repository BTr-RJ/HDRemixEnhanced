package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.content.Context;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.View;
import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.Method;

/** Exercises the installed production view on the device, without injecting game input. */
public final class TouchEditorInstrumentation extends Instrumentation {
    private Throwable failure;
    private int checks;
    private String mode;
    private String detail = "";
    private Object field(Object target, String name) throws Exception {
        Field f = target.getClass().getDeclaredField(name); f.setAccessible(true); return f.get(target);
    }
    private Object call(Object target, String name, Class<?>[] types, Object... args) throws Exception {
        Method m = target.getClass().getDeclaredMethod(name, types); m.setAccessible(true); return m.invoke(target, args);
    }
    private void check(boolean condition) { ++checks; if (!condition) throw new AssertionError("check " + checks); }
    @Override public void onCreate(Bundle args) { super.onCreate(args); mode = args.getString("mode", "verify"); start(); }
    @Override public void onStart() {
        runOnMainSync(() -> { try { if (mode.equals("verify")) verify(); else preferences(); } catch (Throwable error) { failure = error; } });
        Bundle result = new Bundle();
        result.putString("stream", failure == null ? "touch editor device: pass; checks=" + checks + " mode=" + mode + " " + detail
            : "touch editor device: FAIL " + android.util.Log.getStackTraceString(failure));
        finish(failure == null ? -1 : 0, result);
    }
    private void preferences() throws Exception {
        String[] keys = {"touch_size", "touch_inset", "stick_lift", "button_lift", "touch_opacity",
            "left_handed", "hide_with_gamepad", "show_settings_icon", "touch_layout_v1"};
        android.content.SharedPreferences prefs = getTargetContext().getSharedPreferences("android_game_options", 0);
        java.io.File saved = new java.io.File(getTargetContext().getFilesDir(), "v070-touch-test-original.json");
        org.json.JSONObject values = new org.json.JSONObject();
        for (String key : keys) values.put(key, prefs.contains(key) ? prefs.getAll().get(key) : org.json.JSONObject.NULL);
        if (mode.equals("snapshot")) {
            check(!saved.exists());
            try (java.io.FileOutputStream out = new java.io.FileOutputStream(saved)) {
                out.write(values.toString().getBytes(java.nio.charset.StandardCharsets.UTF_8)); out.getFD().sync();
            }
        } else if (mode.equals("restore")) {
            org.json.JSONObject original = new org.json.JSONObject(new String(java.nio.file.Files.readAllBytes(saved.toPath()), java.nio.charset.StandardCharsets.UTF_8));
            android.content.SharedPreferences.Editor edit = prefs.edit();
            for (String key : keys) {
                Object v = original.get(key);
                if (v == org.json.JSONObject.NULL) edit.remove(key);
                else if (v instanceof Boolean) edit.putBoolean(key, (Boolean)v);
                else if (v instanceof Number) edit.putInt(key, ((Number)v).intValue());
                else edit.putString(key, (String)v);
            }
            check(edit.commit()); check(saved.delete());
            values = original;
        } else check(mode.equals("state"));
        detail = "pid=" + android.os.Process.myPid() + " " + values.toString();
    }
    private View create(Class<?> type) throws Exception {
        Constructor<?> ctor = type.getDeclaredConstructor(Context.class, boolean.class);
        ctor.setAccessible(true);
        View view = (View) ctor.newInstance(getTargetContext(), true);
        view.layout(0, 0, 2712, 1220);
        return view;
    }
    private float value(Object target, String name) throws Exception { return (Float) field(target, name); }
    private void touch(View view, int action, float x, float y) {
        MotionEvent event = MotionEvent.obtain(1, 2, action, x, y, 0);
        try { check(view.onTouchEvent(event)); } finally { event.recycle(); }
    }
    private void verify() throws Exception {
        Class<?> type = getTargetContext().getClassLoader().loadClass("org.ssf2t.hdremix.dev.TouchPad");
        View pad = create(type);
        Object[] buttons = (Object[]) field(pad, "actions");
        for (int index = 0; index < 9; ++index) {
            Object button = index < 6 ? buttons[index] : index == 6 ? field(pad, "start") : field(pad, "back");
            float x = index == 8 ? value(pad, "homePadX") : value(button, "x");
            float y = index == 8 ? value(pad, "homePadY") : value(button, "y");
            touch(pad, MotionEvent.ACTION_DOWN, x, y);
            check((Integer) call(pad, "selectedControl", new Class<?>[]{}) == index);
            touch(pad, MotionEvent.ACTION_MOVE, x - 24, y + 30);
            touch(pad, MotionEvent.ACTION_UP, x - 24, y + 30);
            call(pad, "resizeSelected", new Class<?>[]{int.class}, 125);
            check((Integer) call(pad, "selectedSize", new Class<?>[]{}) == 125);
        }
        Object model = field(pad, "individual");
        String encoded = (String) call(model, "encode", new Class<?>[]{});
        check(encoded.startsWith("1;"));
        Method decode = model.getClass().getDeclaredMethod("decode", String.class); decode.setAccessible(true);
        Object restored = decode.invoke(null, encoded);
        View other = create(type);
        call(other, "setIndividualLayout", new Class<?>[]{model.getClass()}, restored);
        Object[] otherButtons = (Object[]) field(other, "actions");
        for (int i = 0; i < 6; ++i) {
            check(Math.abs(value(buttons[i], "x") - value(otherButtons[i], "x")) < .01f);
            check(Math.abs(value(buttons[i], "halfWidth") - value(otherButtons[i], "halfWidth")) < .01f);
        }
        check((Integer) field(pad, "held") == 0); // Preview must never hold game buttons.
        call(model, "reset", new Class<?>[]{});
        call(pad, "setIndividualLayout", new Class<?>[]{model.getClass()}, model);
        for (boolean custom : (boolean[]) field(model, "custom")) check(!custom);
        // Persistence uses the same Android store mechanism without touching player preferences.
        android.content.SharedPreferences prefs = getTargetContext().getSharedPreferences("v070_touch_test", 0);
        try {
            check(prefs.edit().putString("layout", encoded).commit());
            Object loaded = decode.invoke(null, prefs.getString("layout", null));
            check(encoded.equals(call(loaded, "encode", new Class<?>[]{})));
        } finally { getTargetContext().deleteSharedPreferences("v070_touch_test"); }
    }
}
