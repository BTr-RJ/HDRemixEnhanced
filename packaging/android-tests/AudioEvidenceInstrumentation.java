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
    private static native long[] counters(String directory, long rva);
    @Override public void onCreate(Bundle args) {
        super.onCreate(args);
        expectedPid=Integer.parseInt(args.getString("expected_pid", "0"));
        expectedRuntime=args.getString("runtime_sha256", "");
        counterRva=Long.decode(args.getString("counter_rva", "0"));
        start();
    }
    @Override public void onStart() {
        Bundle result=new Bundle();
        try {
            if (android.os.Process.myPid()!=expectedPid) throw new java.io.IOException("Process changed");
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
            long[] before=null,after=null;
            try (PrintWriter writer=new PrintWriter(file,"UTF-8")) {
                writer.println("monotonic_ms,submitted,consumed,silent_blocks,first_ns,last_ns,max_gap_ns");
                for (int sample=0;sample<=30;++sample) {
                    after=counters(getTargetContext().getApplicationInfo().nativeLibraryDir,counterRva);
                    if (before==null) before=after;
                    writer.print(android.os.SystemClock.elapsedRealtime());
                    for (long value:after) { writer.print(','); writer.print(value); }
                    writer.println(); writer.flush();
                    if (sample<30) Thread.sleep(1000);
                }
            }
            result.putString("stream", "path="+file.getAbsolutePath()+" submitted_delta="+
                    (after[0]-before[0])+" silent_delta="+(after[2]-before[2]));
            finish(-1,result);
        } catch (Throwable error) {
            result.putString("stream",android.util.Log.getStackTraceString(error)); finish(0,result);
        }
    }
}
