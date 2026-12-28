package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.graphics.Bitmap;
import android.os.Bundle;
import android.os.SystemClock;
import android.view.InputDevice;
import android.view.MotionEvent;
import java.io.File;
import java.io.FileOutputStream;
import java.util.ArrayList;

/** Explicit physical fight check; runs in the helper process, preserving the active game. */
public final class TouchGestureInstrumentation extends Instrumentation {
    private final ArrayList<Integer> ids = new ArrayList<>();
    private final ArrayList<float[]> points = new ArrayList<>();
    private long began;
    private File folder;
    @Override public void onCreate(Bundle args) { super.onCreate(args); start(); }
    private void event(int action) {
        MotionEvent.PointerProperties[] properties = new MotionEvent.PointerProperties[ids.size()];
        MotionEvent.PointerCoords[] coords = new MotionEvent.PointerCoords[ids.size()];
        for (int i=0;i<ids.size();++i) {
            properties[i]=new MotionEvent.PointerProperties(); properties[i].id=ids.get(i);
            properties[i].toolType=MotionEvent.TOOL_TYPE_FINGER;
            coords[i]=new MotionEvent.PointerCoords(); coords[i].x=points.get(i)[0]; coords[i].y=points.get(i)[1];
            coords[i].pressure=1; coords[i].size=.1f;
        }
        MotionEvent e=MotionEvent.obtain(began,SystemClock.uptimeMillis(),action,ids.size(),properties,coords,
            0,0,1,1,0,0,InputDevice.SOURCE_TOUCHSCREEN,0);
        try { if (!getUiAutomation().injectInputEvent(e,true)) throw new AssertionError("input refused"); }
        finally { e.recycle(); }
    }
    private void down(int id,float x,float y) {
        if (ids.isEmpty()) began=SystemClock.uptimeMillis();
        ids.add(id); points.add(new float[]{x,y});
        event(ids.size()==1 ? MotionEvent.ACTION_DOWN : MotionEvent.ACTION_POINTER_DOWN|((ids.size()-1)<<8));
    }
    private void up(int id) {
        int i=ids.indexOf(id);
        event(ids.size()==1 ? MotionEvent.ACTION_UP : MotionEvent.ACTION_POINTER_UP|(i<<8));
        ids.remove(i);points.remove(i);
    }
    private void shot(String name) throws Exception {
        Bitmap image=getUiAutomation().takeScreenshot();
        if (image==null) throw new AssertionError("screenshot unavailable");
        try (FileOutputStream out=new FileOutputStream(new File(folder,name+".png"))) {
            image.compress(Bitmap.CompressFormat.PNG,100,out);
        } finally { image.recycle(); }
    }
    @Override public void onStart() {
        Bundle result=new Bundle();
        try {
            android.view.accessibility.AccessibilityNodeInfo active = null;
            for (int attempt=0;attempt<20 && active==null;++attempt) {
                active=getUiAutomation().getRootInActiveWindow();
                if (active==null) SystemClock.sleep(200);
            }
            if (active==null || !"org.ssf2t.hdremix.dev".contentEquals(active.getPackageName()))
                throw new AssertionError("game must be in foreground, in Training, with recorded test layout");
            folder=new File(getContext().getExternalFilesDir(null),"v070-fight-"+System.currentTimeMillis());
            if (!folder.mkdirs()) throw new AssertionError("output directory");
            shot("00-neutral");
            down(3,1718,542); SystemClock.sleep(65); shot("01-relocated-X"); up(3); SystemClock.sleep(600);
            down(11,2418,895); SystemClock.sleep(100); shot("02-LB"); up(11); SystemClock.sleep(600);
            down(12,2418,1095); SystemClock.sleep(100); shot("03-RB"); up(12); SystemClock.sleep(600);
            down(9,620,1120); SystemClock.sleep(200);
            down(3,1718,542); down(11,2418,895); shot("04-diagonal-X-LB");
            up(3); shot("05-release-X-retain-LB-stick"); up(11); up(9); SystemClock.sleep(600);
            down(17,900,750); points.set(0,new float[]{1000,650}); event(MotionEvent.ACTION_MOVE);
            SystemClock.sleep(150); shot("06-floating-diagonal");
            event(MotionEvent.ACTION_CANCEL); ids.clear(); points.clear(); SystemClock.sleep(700);
            shot("07-cancel-neutral");
            result.putString("stream","physical touch gestures injected; visual review required; "+folder);
            finish(-1,result);
        } catch(Throwable e) {
            if (!ids.isEmpty()) { event(MotionEvent.ACTION_CANCEL); ids.clear(); points.clear(); }
            result.putString("stream",android.util.Log.getStackTraceString(e));finish(0,result);
        }
    }
}
