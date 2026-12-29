package org.ssf2t.hdremix.touchtest;

import android.app.Activity;
import android.app.Instrumentation;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;

/** Private lifecycle probe: normal Activity.finish(), never process termination. */
public final class ActivityFinishInstrumentation extends Instrumentation {
    private int expectedPid;
    @Override public void onCreate(Bundle args) {
        super.onCreate(args);
        expectedPid = Integer.parseInt(args.getString("expected_pid", "0"));
        start();
    }
    @Override public void onStart() {
        Bundle result = new Bundle();
        try {
            if (android.os.Process.myPid() != expectedPid) throw new AssertionError("Target restarted");
            Class<?> sdl = Class.forName("org.libsdl.app.SDLActivity", true, getTargetContext().getClassLoader());
            Object context = sdl.getMethod("getContext").invoke(null);
            if (!(context instanceof Activity) || !context.getClass().getName().equals("org.ssf2t.hdremix.dev.MainActivity"))
                throw new AssertionError("Expected game Activity");
            final Activity activity = (Activity)context;
            new Handler(Looper.getMainLooper()).post(activity::finish);
            result.putString("stream", "Normal Activity.finish posted; this is not evidence of completed native teardown.");
            finish(-1, result);
        } catch (Throwable error) {
            result.putString("stream", android.util.Log.getStackTraceString(error)); finish(0, result);
        }
    }
}
