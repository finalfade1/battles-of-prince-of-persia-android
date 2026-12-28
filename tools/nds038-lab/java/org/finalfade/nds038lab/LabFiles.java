package org.finalfade.nds038lab;

import android.content.Context;
import android.os.Build;
import android.os.PowerManager;
import org.json.JSONObject;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;

final class LabFiles {
    static final String RUN = "run";
    static File sessions(Context c) { return new File(c.getFilesDir(),"sessions"); }
    static File session(Context c,String id) throws IOException {
        if (id==null || !id.matches("[0-9]{13}-[a-f0-9]{8}")) throw new IOException("Invalid session ID");
        File f=new File(sessions(c),id);
        if (!f.isDirectory()) throw new IOException("Missing session");
        return f;
    }
    static File latest(Context c) {
        File[] items=sessions(c).listFiles(File::isDirectory);
        if(items==null||items.length==0)return null;
        Arrays.sort(items,Comparator.comparing(File::getName));
        return items[items.length-1];
    }
    static void write(File f,String value) throws IOException {
        try (FileOutputStream o=new FileOutputStream(f)) { o.write(value.getBytes(StandardCharsets.UTF_8)); }
    }
    static String read(File f,int max) {
        if (!f.isFile()) return "";
        try (FileInputStream i=new FileInputStream(f)) {
            byte[] data=new byte[(int)Math.min(f.length(),max)];
            int n=0,r;while(n<data.length&&(r=i.read(data,n,data.length-n))>0)n+=r;
            return new String(data,0,n,StandardCharsets.UTF_8);
        } catch (IOException e) { return "READ ERROR: "+e; }
    }
    static void append(File f,String v) {
        try (FileOutputStream s=new FileOutputStream(f,true)) {
            s.write((System.currentTimeMillis()+" "+v+"\n").getBytes(StandardCharsets.UTF_8));
        } catch(IOException ignored) {}
    }
    static File newSession(Context c) throws IOException {
        File f=new File(sessions(c),System.currentTimeMillis()+"-"+UUID.randomUUID().toString().substring(0,8));
        if(!f.mkdirs())throw new IOException("Could not create run directory");
        try(InputStream i=c.getAssets().open("nds038-sweep.nds"); FileOutputStream o=new FileOutputStream(new File(f,"fixture.nds"))) {
            copy(i,o,1024*1024);
        }
        write(new File(f,"fixture.toml"),"# Independent 038 stress sweep session\n");
        new File(f,"diagnostics").mkdirs();
        new File(f,"states").mkdirs();
        write(new File(f,"device.txt"),"NDS Runtime Lab 038 / independent CPU budget sweep\n"
            +"Manufacturer: "+Build.MANUFACTURER+"\nModel: "+Build.MODEL+"\nAndroid: "+Build.VERSION.RELEASE
            +" (SDK "+Build.VERSION.SDK_INT+")\nABI: "+Arrays.toString(Build.SUPPORTED_ABIS)
            +"\nThermal start: "+thermal(c)+"\nSession: "+f.getName()+"\n");
        return f;
    }
    static int thermal(Context c) {
        if(Build.VERSION.SDK_INT>=29) {
            PowerManager p=(PowerManager)c.getSystemService(Context.POWER_SERVICE);
            if(p!=null) return p.getCurrentThermalStatus();
        }
        return -1;
    }
    static final class Stats {
        int intervals,saves,loads,saveFailures,loadFailures;
        long frames,underruns,finalUnderruns=-1;
        boolean counterMonotonic=false;
        double min=Double.POSITIVE_INFINITY,sum;
        List<Double> fps=new ArrayList<>();
        String exit="",soak="",audioDriver="";
        void accept(JSONObject j) {
            String kind=j.optString("kind");
            if("perf".equals(kind)) {
                double v=j.optDouble("fps",Double.NaN);
                if(Double.isFinite(v)&&v>=0) {intervals++;fps.add(v);min=Math.min(min,v);sum+=v;}
                frames=Math.max(frames,j.optLong("frames"));
                underruns+=Math.max(0,j.optLong("underruns_delta"));
            } else if("audio_final".equals(kind)) {
                underruns+=Math.max(0,j.optLong("underruns_delta"));
                finalUnderruns=j.optLong("underruns_total",-1);
                counterMonotonic=j.optBoolean("counter_monotonic");
            } else if("event".equals(kind)) {
                if("savestate_save".equals(j.optString("event"))) {
                    if(j.optBoolean("ok"))saves++;else saveFailures++;
                } else if("savestate_load".equals(j.optString("event"))) {
                    if(j.optBoolean("ok"))loads++;else loadFailures++;
                }
            }
        }
        double median() { if(fps.isEmpty())return Double.NaN;
            Collections.sort(fps);int n=fps.size();return (fps.get((n-1)/2)+fps.get(n/2))/2; }
        String summary() {
            return "Latest test\n"+
                "Runtime: "+(exit.isEmpty()?"no completed exit recorded":exit.trim())+
                "\nMeasured intervals: "+intervals+"  ·  Frames observed: "+frames+
                "\nMedian FPS: "+(intervals==0?"not available":String.format(Locale.US,"%.1f",median()))+
                "\nAudio underrun increments (including final tail): "+underruns+
                "\nNative cumulative underruns: "+(finalUnderruns<0?"not finalized":Long.toString(finalUnderruns))+
                "\nAccounting reconciliation: "+(finalUnderruns<0?"pending":
                    (counterMonotonic&&finalUnderruns==underruns?"PASS":"MISMATCH"))+
                "\nExpected presentations: 1980; no planned save/load operations"+
                (audioDriver.isEmpty()?"":"\n"+audioDriver)+
                (soak.isEmpty()?"":"\n"+soak);
        }
    }
    static Stats stats(File f) { return stats(f,true); }
    static Stats stats(File f,boolean includeLog) {
        Stats s=new Stats();
        File[] files=new File(f,"diagnostics").listFiles(x->x.getName().startsWith("performance-")&&x.getName().endsWith(".jsonl"));
        if(files!=null)for(File file:files) {
            try(BufferedReader b=new BufferedReader(new InputStreamReader(new FileInputStream(file),StandardCharsets.UTF_8))) {
                String line; while((line=b.readLine())!=null) {
                    try {s.accept(new JSONObject(line));}catch(Exception ignored){} 
                }
            } catch(IOException ignored){}
        }
        s.exit=read(new File(f,"exit.txt"),1024);
        // Streaming scan keeps large logs out of the UI thread's memory.
        File log=new File(f,"runtime.log");
        if(includeLog&&log.isFile())try(BufferedReader b=new BufferedReader(new InputStreamReader(new FileInputStream(log),StandardCharsets.UTF_8))) {
            String line; while((line=b.readLine())!=null) {
                if(line.startsWith("[sdl] audio driver=")||line.startsWith("[sdl] audio unavailable:"))s.audioDriver=line;
                if(line.startsWith("[sdl] soak:"))s.soak=line;
            }
        }catch(IOException ignored){}
        return s;
    }
    static void copy(InputStream i,OutputStream o,long max) throws IOException {
        byte[] buffer=new byte[32768];long total=0;int n;
        while((n=i.read(buffer))!=-1) { total+=n;if(total>max)throw new IOException("File exceeds report size limit");o.write(buffer,0,n); }
    }
    static void add(ZipOutputStream z,File f,String entry,long max) throws IOException {
        if(!f.isFile())return;
        z.putNextEntry(new ZipEntry(entry));
        try(InputStream i=new FileInputStream(f)){ copy(i,z,max); }
        z.closeEntry();
    }
    static File bundle(Context c,File f,String observations) throws IOException {
        File report=new File(c.getCacheDir(),"nds038-lab-report.zip");
        File tmp=new File(c.getCacheDir(),"nds038-lab-report.tmp");
        try(ZipOutputStream z=new ZipOutputStream(new FileOutputStream(tmp))) {
            z.putNextEntry(new ZipEntry("summary.txt"));
            z.write((stats(f).summary()+"\n\nObservations: "+observations+
                "\nOriginal CPU-budget sweep, exact generic037 SDL2 runtime, no title-specific frontend or content.\n").getBytes(StandardCharsets.UTF_8));
            z.closeEntry();
            z.putNextEntry(new ZipEntry("phase_plan.txt"));
            z.write(("8 phases of 240 guest frames; 48 triangles throughout; no save/load.\n"
              +"Phase 0 frames 0-239: control, 0 iterations\n"
              +"Phase 1 frames 240-479: 1000 iterations\n"
              +"Phase 2 frames 480-719: 2400 iterations\n"
              +"Phase 3 frames 720-959: 3200 iterations\n"
              +"Phase 4 frames 960-1199: 6500 iteration ceiling\n"
              +"Phase 5 frames 1200-1439: 1000/6500 iteration ceiling alternates every 60 guest frames\n"
              +"Phase 6 frames 1440-1679: 2400 iterations\n"
              +"Phase 7 frames 1680-1919: control, 0 iterations; final 60 frames hold control\n"
              +"Deadline guard caps actual work to reserve 32 scanlines for geometry. Requested iterations are ceilings. Cycles per ARM9 video frame=1120380; discard intervals intersecting boundary (+/-2 frames).\n")
              .getBytes(StandardCharsets.UTF_8));
            z.closeEntry();
            for(String name:new String[]{"device.txt","timeline.txt","exit.txt","runtime.log"}) {
                File part=new File(f,name);
                if(part.isFile()&&part.length()<=16L*1024*1024) add(z,part,name,16L*1024*1024);
                else if(part.isFile()) {
                    z.putNextEntry(new ZipEntry(name+".omitted.txt"));
                    z.write(("Exceeded 16 MiB: "+part.length()+" bytes\n").getBytes(StandardCharsets.UTF_8));
                    z.closeEntry();
                }
            }
            File[] logs=new File(f,"diagnostics").listFiles(x->x.getName().startsWith("performance-")&&x.getName().endsWith(".jsonl"));
            if(logs!=null)for(File log:logs) add(z,log,"diagnostics/"+log.getName(),16L*1024*1024);
        }
        if(report.exists()&&!report.delete())throw new IOException("Could not replace previous report");
        if(!tmp.renameTo(report))throw new IOException("Could not finalize report");
        return report;
    }
}
