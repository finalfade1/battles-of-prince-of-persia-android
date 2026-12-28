package org.finalfade.nds039lab;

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
    static File cartDir(Context c) {File f=new File(c.getFilesDir(),"cartridges");f.mkdirs();return f;}
    static final class Cart {
        final String sha1,sha256; final long size; final File image,seed;
        Cart(Context c,String a,String b,long n) {
            sha1=a;sha256=b;size=n;
            image=new File(cartDir(c),"cart-"+a+".nds");
            seed=new File(cartDir(c),"seed-"+a+".sav");
        }
    }
    static Cart selected(Context c) {
        android.content.SharedPreferences pref=c.getSharedPreferences("cartridge",0);
        String a=pref.getString("sha1",""),b=pref.getString("sha256","");long n=pref.getLong("size",0);
        if(!a.matches("[0-9a-f]{40}")||!b.matches("[0-9a-f]{64}")||n<512||n>CartridgeInput.MAX)return null;
        Cart cart=new Cart(c,a,b,n);
        return cart.image.isFile()&&cart.image.length()==n?cart:null;
    }
    static Cart importCart(Context c,InputStream in) throws IOException {
        File temp=File.createTempFile("import-",".tmp",cartDir(c));
        try {
            CartridgeInput.Identity id=CartridgeInput.copyVerified(in,temp);
            Cart newCart=new Cart(c,id.sha1,id.sha256,id.size);
            // Replace atomically on the private filesystem. The chosen source is never written.
            if(!temp.renameTo(newCart.image))throw new IOException("Could not finalize cartridge copy.");
            if(!c.getSharedPreferences("cartridge",0).edit().putString("sha1",id.sha1)
                .putString("sha256",id.sha256).putLong("size",id.size).commit())
                throw new IOException("Could not record selected cartridge.");
            for(File old:Objects.requireNonNull(cartDir(c).listFiles()))
                if((old.getName().startsWith("cart-")||old.getName().startsWith("seed-"))
                    &&!old.equals(newCart.image)&&!old.equals(newCart.seed))old.delete();
            return newCart;
        }finally{temp.delete();}
    }
    static void importSeed(Context c,Cart cart,InputStream in)throws IOException {
        if(cart==null)throw new IOException("Select a cartridge first.");
        File tmp=File.createTempFile("save-",".tmp",cartDir(c));
        try {
            try(FileOutputStream o=new FileOutputStream(tmp)){copy(in,o,8192);o.getFD().sync();}
            if(tmp.length()!=8192)throw new IOException("Only 8192-byte raw EEPROM saves are supported in this lab.");
            if(!tmp.renameTo(cart.seed))throw new IOException("Could not finalize private save copy.");
        }finally{tmp.delete();}
    }
    static void clearCart(Context c) {
        c.getSharedPreferences("cartridge",0).edit().clear().commit();
        File[] fs=cartDir(c).listFiles();if(fs!=null)for(File f:fs)f.delete();
    }
    static File newSession(Context c,Cart cart) throws IOException {
        if(cart==null||!cart.image.isFile())throw new IOException("Select a raw .nds cartridge first.");
        File f=new File(sessions(c),System.currentTimeMillis()+"-"+UUID.randomUUID().toString().substring(0,8));
        if(!f.mkdirs())throw new IOException("Could not create run directory");
        write(new File(f,"cartridge.toml"),"[game]\nsha1=\""+cart.sha1+"\"\n[cartridge]\nsave_type=\"eeprom\"\nsave_size=8192\n");
        write(new File(f,"cartridge-path.txt"),cart.image.getAbsolutePath());
        boolean seed=cart.seed.isFile()&&cart.seed.length()==8192;
        if(seed)try(InputStream i=new FileInputStream(cart.seed);OutputStream o=new FileOutputStream(new File(f,"session.sav"))){copy(i,o,8192);}
        new File(f,"diagnostics").mkdirs();new File(f,"states").mkdirs();
        write(new File(f,"device.txt"),"NDS Runtime Lab 039 / local cartridge session\n"
            +"Manufacturer: "+Build.MANUFACTURER+"\nModel: "+Build.MODEL+"\nAndroid: "+Build.VERSION.RELEASE
            +" (SDK "+Build.VERSION.SDK_INT+")\nABI: "+Arrays.toString(Build.SUPPORTED_ABIS)
            +"\nThermal start: "+thermal(c)+"\nSession: "+f.getName()+"\n"
            +"Cartridge SHA-1: "+cart.sha1+"\nCartridge SHA-256: "+cart.sha256+"\nCartridge bytes: "+cart.size
            +"\nSave: "+(seed?"private 8192-byte EEPROM session copy":"battery persistence disabled")+
            "\nBoot: generic FreeBIOS direct / network disabled\n");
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
                "\nManual gameplay; no prescribed frame count"+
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
        File report=new File(c.getCacheDir(),"nds039-lab-report.zip");
        File tmp=new File(c.getCacheDir(),"nds039-lab-report.tmp");
        try(ZipOutputStream z=new ZipOutputStream(new FileOutputStream(tmp))) {
            z.putNextEntry(new ZipEntry("summary.txt"));
            z.write((stats(f).summary()+"\n\nObservations: "+observations+
                "\nLocal cartridge diagnostic, exact generic037 SDL2 runtime; no bundled cartridge, no ROM or save export.\n").getBytes(StandardCharsets.UTF_8));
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
