package org.ssf2t.hdremix.touchtest;

import android.app.Instrumentation;
import android.os.Bundle;
import java.io.File;
import java.io.PrintWriter;
import java.nio.file.Files;
import java.util.ArrayList;
import org.json.JSONArray;
import org.json.JSONObject;

/** Private same-process A/B. Only two symbol-identified XACT rendering threads. */
public final class AudioSchedulingTrialInstrumentation extends Instrumentation {
    private int expectedPid;
    private String mode;
    @Override public void onCreate(Bundle args) {
        super.onCreate(args);expectedPid=Integer.parseInt(args.getString("expected_pid","0"));
        mode=args.getString("mode","");start();
    }
    @Override public void onStart() {
        Bundle result=new Bundle();
        ArrayList<Integer> changed=new ArrayList<>(),previous=new ArrayList<>();
        try {
            if(android.os.Process.myPid()!=expectedPid || !mode.matches("query|normal|audio"))
                throw new java.io.IOException("Explicit own PID and bounded mode required");
            System.loadLibrary("touchobserver");
            java.lang.reflect.Method sample=LiveThreadEvidenceInstrumentation.class.getDeclaredMethod("nativeThreadFrames",int.class);
            sample.setAccessible(true);
            File[] tasks=new File("/proc/self/task").listFiles();
            if(tasks==null) throw new java.io.IOException("Cannot list own threads");
            JSONArray rows=new JSONArray();ArrayList<Integer> targets=new ArrayList<>();int inspected=0;
            for(File task:tasks) {
                String name;
                try{name=new String(Files.readAllBytes(new File(task,"comm").toPath()),"UTF-8").trim();}
                catch(java.nio.file.NoSuchFileException ended){continue;}
                if(!name.startsWith("XThread")) continue;
                if(++inspected>16) throw new java.io.IOException("Guest thread inspection bound exceeded");
                int tid=Integer.parseInt(task.getName());String frames=(String)sample.invoke(null,tid);
                String symbol=frames.contains("tu023_sub_839CCC90")?"tu023_sub_839CCC90":
                    (frames.contains("tu023_sub_839CCD58")?"tu023_sub_839CCD58":"");
                if(symbol.isEmpty())continue;
                JSONObject row=new JSONObject();row.put("tid",tid);row.put("name",name);row.put("symbol",symbol);
                row.put("before",android.os.Process.getThreadPriority(tid));rows.put(row);targets.add(tid);
            }
            if(targets.size()!=2) throw new java.io.IOException("Both XACT renderer threads must be identified");
            if(!mode.equals("query"))for(int i=0;i<targets.size();++i) {
                int tid=targets.get(i),before=android.os.Process.getThreadPriority(tid);
                if(before!=-4 && before!=-16) throw new java.io.IOException("Unexpected existing thread policy");
                previous.add(before);changed.add(tid);
                android.os.Process.setThreadPriority(tid,mode.equals("audio")?-16:-4);
            }
            for(int i=0;i<targets.size();++i) rows.getJSONObject(i).put("after",android.os.Process.getThreadPriority(targets.get(i)));
            JSONObject report=new JSONObject();report.put("pid",expectedPid);report.put("mode",mode);report.put("threads",rows);
            File file=new File(getTargetContext().getExternalFilesDir(null),"v070-audio-scheduling-"+System.currentTimeMillis()+".json");
            try(PrintWriter output=new PrintWriter(file,"UTF-8")){output.println(report.toString(2));}
            result.putString("stream","path="+file.getAbsolutePath()+" "+report.toString());finish(-1,result);
        }catch(Throwable error){
            for(int i=changed.size()-1;i>=0;--i)try{android.os.Process.setThreadPriority(changed.get(i),previous.get(i));}catch(Throwable ignored){}
            result.putString("stream",android.util.Log.getStackTraceString(error));finish(0,result);
        }
    }
}
