package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.content.Context;
import android.os.Bundle;
import android.os.SystemClock;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.View;
import java.lang.reflect.*;
import java.io.*;
import java.security.MessageDigest;
import java.util.ArrayList;

/** Test-only observer for the exact installed development core, never shipped. */
public final class TouchNativeInstrumentation extends Instrumentation {
    private static native void attach(Class<?> activity, String directory);
    private static native int heldNative();
    private Throwable failure;
    private int checks;
    private View pad;
    private final ArrayList<Integer> ids = new ArrayList<>();
    private final ArrayList<float[]> points = new ArrayList<>();
    private long began;
    private Object field(Object target,String name) throws Exception {
        Field f=target.getClass().getDeclaredField(name); f.setAccessible(true); return f.get(target);
    }
    private float value(Object target,String name) throws Exception { return (Float)field(target,name); }
    private void expect(int mask) throws Exception {
        ++checks;
        int javaHeld=(Integer)field(pad,"held"), nativeHeld=heldNative();
        if(javaHeld!=mask || nativeHeld!=mask)
            throw new AssertionError("check="+checks+" expected="+mask+" Java="+javaHeld+" JNI="+nativeHeld);
    }
    private void event(int action) {
        MotionEvent.PointerProperties[] properties=new MotionEvent.PointerProperties[ids.size()];
        MotionEvent.PointerCoords[] coords=new MotionEvent.PointerCoords[ids.size()];
        for(int i=0;i<ids.size();++i) {
            properties[i]=new MotionEvent.PointerProperties();properties[i].id=ids.get(i);
            properties[i].toolType=MotionEvent.TOOL_TYPE_FINGER;
            coords[i]=new MotionEvent.PointerCoords();coords[i].x=points.get(i)[0];coords[i].y=points.get(i)[1];
            coords[i].pressure=1;coords[i].size=.1f;
        }
        MotionEvent e=MotionEvent.obtain(began,SystemClock.uptimeMillis(),action,ids.size(),properties,coords,
            0,0,1,1,0,0,InputDevice.SOURCE_TOUCHSCREEN,0);
        try { if(!pad.onTouchEvent(e)) throw new AssertionError("event refused"); }
        finally { e.recycle(); }
    }
    private void down(int id,float x,float y) {
        if(ids.isEmpty())began=SystemClock.uptimeMillis();
        ids.add(id);points.add(new float[]{x,y});
        event(ids.size()==1?MotionEvent.ACTION_DOWN:MotionEvent.ACTION_POINTER_DOWN|((ids.size()-1)<<8));
    }
    private void up(int id) {
        int i=ids.indexOf(id);event(ids.size()==1?MotionEvent.ACTION_UP:MotionEvent.ACTION_POINTER_UP|(i<<8));
        ids.remove(i);points.remove(i);
    }
    private void cancel() { if(!ids.isEmpty()){event(MotionEvent.ACTION_CANCEL);ids.clear();points.clear();} }
    private void verify() throws Exception {
        Class<?> type=getTargetContext().getClassLoader().loadClass("org.ssf2t.hdremix.dev.TouchPad");
        Constructor<?> ctor=type.getDeclaredConstructor(Context.class);ctor.setAccessible(true);
        pad=(View)ctor.newInstance(getTargetContext());pad.layout(0,0,2712,1220);
        Object[] buttons=(Object[])field(pad,"actions");
        float sx=value(pad,"homePadX"),sy=value(pad,"homePadY"),r=value(pad,"padRadius")*.55f;
        int[] masks={0x4000,0x8000,0x100,0x1000,0x2000,0x200};
        for(int i=0;i<6;++i) {
            down(11,value(buttons[i],"x"),value(buttons[i],"y"));expect(masks[i]);up(11);expect(0);
        }
        down(19,sx+r,sy+r);expect(10);
        down(3,value(buttons[0],"x"),value(buttons[0],"y"));expect(10|0x4000);
        down(27,value(buttons[2],"x"),value(buttons[2],"y"));expect(10|0x4100);
        up(3);expect(10|0x100);up(19);expect(0x100);up(27);expect(0);
        down(9,900,600);expect(0);points.set(0,new float[]{1000,500});event(MotionEvent.ACTION_MOVE);expect(9);
        down(22,value(buttons[5],"x"),value(buttons[5],"y"));expect(9|0x200);
        cancel();expect(0);
        // Repositioned production layout, then a three-attack chord.
        Object layout=field(pad,"individual");
        boolean[] custom=(boolean[])field(layout,"custom");float[] x=(float[])field(layout,"x"),y=(float[])field(layout,"y");
        custom[0]=true;x[0]=.62f;y[0]=.44f;
        Method set=type.getDeclaredMethod("setIndividualLayout",layout.getClass());set.setAccessible(true);set.invoke(pad,layout);
        down(4,value(buttons[0],"x"),value(buttons[0],"y"));expect(0x4000);
        down(15,value(buttons[1],"x"),value(buttons[1],"y"));expect(0xc000);
        down(30,value(buttons[2],"x"),value(buttons[2],"y"));expect(0xc100);
        up(15);expect(0x4100);cancel();expect(0);
    }
    @Override public void onCreate(Bundle args){super.onCreate(args);start();}
    @Override public void onStart() {
        Bundle result=new Bundle();
        try {
            String directory=getTargetContext().getApplicationInfo().nativeLibraryDir;
            MessageDigest sha=MessageDigest.getInstance("SHA-256");
            try(InputStream in=new FileInputStream(directory+"/libssf2t_hd_remix.so")) {
                byte[] buffer=new byte[65536];for(int n;(n=in.read(buffer))>0;)sha.update(buffer,0,n);
            }
            StringBuilder hash=new StringBuilder();for(byte b:sha.digest())hash.append(String.format("%02x",b));
            if(!hash.toString().equals("4ac60de66dad2348c19a02a9de04690bbb478935a69e6d3162c7e31d8810305d"))
                throw new AssertionError("observer is bound to a different core");
            System.load(getContext().getApplicationInfo().nativeLibraryDir+"/libtouchobserver.so");
            Class<?> activity=getTargetContext().getClassLoader().loadClass("org.ssf2t.hdremix.dev.MainActivity");
            attach(activity,directory);
            runOnMainSync(()->{try{verify();}catch(Throwable error){failure=error;}finally{cancel();}});
            if(failure!=null)throw failure;
            result.putString("stream","PASS: production TouchPad + installed JNI; "+checks+" native mask assertions; preferences untouched");
            finish(-1,result);
        } catch(Throwable error) {result.putString("stream",android.util.Log.getStackTraceString(error));finish(0,result);}
    }
}
