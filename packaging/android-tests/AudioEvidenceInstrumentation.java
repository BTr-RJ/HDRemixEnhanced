package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.os.Bundle;
import java.io.File;
import java.io.PrintWriter;

/** Read-only counters from a private diagnostic runtime. Never records sound. */
public final class AudioEvidenceInstrumentation extends Instrumentation {
    private int expectedPid;
    private String expectedRuntime;
    private long counterRva;
    private int durationSeconds;
    private boolean causal, captureStacks;
    private int[] producerTids=new int[0];
    private static native long[] counters(String directory, long rva, int count);
    @Override public void onCreate(Bundle args) {
        super.onCreate(args);
        expectedPid=Integer.parseInt(args.getString("expected_pid", "0"));
        expectedRuntime=args.getString("runtime_sha256", "");
        counterRva=Long.decode(args.getString("counter_rva", "0"));
        durationSeconds=Integer.parseInt(args.getString("duration_seconds","30"));
        causal=Boolean.parseBoolean(args.getString("causal","false"));
        captureStacks=Boolean.parseBoolean(args.getString("capture_stacks","false"));
        String producers=args.getString("producer_tids","");
        if(!producers.isEmpty()) {
            String[] ids=producers.split(",");producerTids=new int[ids.length];
            for(int i=0;i<ids.length;++i) producerTids[i]=Integer.parseInt(ids[i]);
        }
        start();
    }
    @Override public void onStart() {
        Bundle result=new Bundle();
        try {
            if (android.os.Process.myPid()!=expectedPid) throw new java.io.IOException("Process changed");
            if (durationSeconds<30 || durationSeconds>300 || (captureStacks && !causal))
                throw new java.io.IOException("Invalid bounded observation");
            if(producerTids.length>2 || (producerTids.length>0 && !captureStacks))
                throw new java.io.IOException("Invalid producer inspection bound");
            for(int tid:producerTids) {
                File comm=new File("/proc/self/task/"+tid+"/comm");
                if(tid<=0 || !comm.isFile() || !new String(java.nio.file.Files.readAllBytes(comm.toPath()),"UTF-8").startsWith("XThread"))
                    throw new java.io.IOException("Producer is not a guest thread in this process");
            }
            System.loadLibrary("touchobserver");
            File runtime=new File(getTargetContext().getApplicationInfo().nativeLibraryDir,"librexruntime.so");
            if (!runtime.isFile() || runtime.length()>32000000) throw new java.io.IOException("Runtime path differs");
            byte[] digest=java.security.MessageDigest.getInstance("SHA-256").digest(java.nio.file.Files.readAllBytes(runtime.toPath()));
            StringBuilder hash=new StringBuilder();
            for (byte value:digest) hash.append(String.format(java.util.Locale.ROOT,"%02x",value&255));
            if (!expectedRuntime.matches("[a-f0-9]{64}") || !hash.toString().equals(expectedRuntime) ||
                    counterRva<4096 || counterRva>32000000)
                throw new java.io.IOException("Private diagnostic runtime hash differs");
            File file=new File(getTargetContext().getExternalFilesDir(null),
                    "v070-audio-counters-"+System.currentTimeMillis()+".csv");
            File stackFile=new File(getTargetContext().getExternalFilesDir(null),
                    "v070-audio-stacks-"+System.currentTimeMillis()+".txt");
            java.lang.reflect.Method sample=LiveThreadEvidenceInstrumentation.class.getDeclaredMethod("nativeThreadFrames",int.class);
            sample.setAccessible(true);
            int stackCount=0;
            long[] before=null,after=null;
            try (PrintWriter writer=new PrintWriter(file,"UTF-8"); PrintWriter stacks=new PrintWriter(stackFile,"UTF-8")) {
                writer.println("monotonic_ms,submitted,consumed,silent_blocks,first_ns,last_ns,max_gap_ns"+
                    (causal?",phase,phase_begin_ns,callback_begin_ns,worker_tid,xma_jobs,xma_stale,max_callback_ns,max_request_samples,last_empty_phase,events,max_driver_lock_ns,now_ns":""));
                for (int index=0;index<=durationSeconds;++index) {
                    after=counters(getTargetContext().getApplicationInfo().nativeLibraryDir,counterRva,causal?18:6);
                    if (before==null) before=after;
                    writer.print(android.os.SystemClock.elapsedRealtime());
                    for (long value:after) { writer.print(','); writer.print(value); }
                    writer.println(); writer.flush();
                    if(captureStacks && stackCount<12 && after[8]>0 && after[17]-after[8]>25000000L) {
                        stacks.println("sample="+index+" phase="+after[6]+" callback_age_us="+((after[17]-after[8])/1000));
                        try { stacks.println((String)sample.invoke(null,(int)after[9])); }
                        catch(Throwable unavailable) { stacks.println("unavailable: "+unavailable.getClass().getSimpleName()); }
                        for(int tid:producerTids) {
                            stacks.println("producer_tid="+tid);
                            try {stacks.println((String)sample.invoke(null,tid));}
                            catch(Throwable unavailable){stacks.println("unavailable: "+unavailable.getClass().getSimpleName());}
                        }
                        stacks.flush();++stackCount;
                    }
                    if (index<durationSeconds) Thread.sleep(1000);
                }
            }
            result.putString("stream", "path="+file.getAbsolutePath()+" stacks_path="+stackFile.getAbsolutePath()+" submitted_delta="+
                    (after[0]-before[0])+" silent_delta="+(after[2]-before[2]));
            finish(-1,result);
        } catch (Throwable error) {
            result.putString("stream",android.util.Log.getStackTraceString(error)); finish(0,result);
        }
    }
}
