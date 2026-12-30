package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.os.Bundle;
import java.io.File;
import java.io.PrintWriter;
import java.nio.file.Files;

/** Read-only timing and stacks for at most four audio/SDL/guest threads. */
public final class ThreadTimingEvidenceInstrumentation extends Instrumentation {
    private int expectedPid;
    @Override public void onCreate(Bundle args) {
        super.onCreate(args);expectedPid=Integer.parseInt(args.getString("expected_pid","0"));start();
    }
    @Override public void onStart() {
        Bundle result=new Bundle();
        try {
            if(android.os.Process.myPid()!=expectedPid) throw new java.io.IOException("Process changed");
            System.loadLibrary("touchobserver");
            java.lang.reflect.Method sample=LiveThreadEvidenceInstrumentation.class.getDeclaredMethod("nativeThreadFrames",int.class);
            sample.setAccessible(true);
            File file=new File(getTargetContext().getExternalFilesDir(null),"v070-thread-timing-"+System.currentTimeMillis()+".txt");
            File[] tasks=new File("/proc/self/task").listFiles();
            if(tasks==null) throw new java.io.IOException("Cannot list own threads");
            int count=0;
            try(PrintWriter output=new PrintWriter(file,"UTF-8")) {
                for(File task:tasks) {
                    String name;
                    try {name=new String(Files.readAllBytes(new File(task,"comm").toPath()),"UTF-8").trim();}
                    catch(java.nio.file.NoSuchFileException ended) {continue;}
                    if(!name.startsWith("Audio Worker") && !name.startsWith("XMA Decoder") &&
                            !name.startsWith("SDLThread") && !name.startsWith("MainXThread")) continue;
                    output.println("name="+name);
                    output.println((String)sample.invoke(null,Integer.parseInt(task.getName())));
                    if(++count==4) break;
                }
            }
            result.putString("stream","path="+file.getAbsolutePath()+" sampled_threads="+count);finish(-1,result);
        } catch(Throwable error) {
            result.putString("stream",android.util.Log.getStackTraceString(error));finish(0,result);
        }
    }
}
