package org.finalfade.nds043lab;
import android.content.Context;
import android.os.Build;
import android.os.PowerManager;
import android.os.SystemClock;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.*;
import java.util.zip.*;

final class Lab {
    static final String FIXTURE_SHA="ea0f91e06f14482a2bc5a677fb9857d188663f20b35ffcae7fdc27dc211395d8";
    static final String[] ORDER={"control","candidate","candidate","control","control","candidate"};
    static File directory(Context c){return new File(c.getFilesDir(),"series");}
    static String runName(int i){return String.format(Locale.US,"run%02d-%s",i+1,ORDER[i]);}
    static File series(Context c,String id)throws IOException {
        if(id==null||!id.matches("[0-9]{13}-[a-f0-9]{8}"))throw new IOException("Invalid series");
        File f=new File(directory(c),id);if(!f.isDirectory())throw new IOException("No series");return f;
    }
    static File latest(Context c){File[] a=directory(c).listFiles(File::isDirectory);if(a==null||a.length==0)return null;Arrays.sort(a,Comparator.comparing(File::getName));return a[a.length-1];}
    static int thermal(Context c){if(Build.VERSION.SDK_INT<29)return -1;PowerManager p=(PowerManager)c.getSystemService(Context.POWER_SERVICE);return p==null?-1:p.getCurrentThermalStatus();}
    static void write(File f,String s)throws IOException{try(FileOutputStream o=new FileOutputStream(f)){o.write(s.getBytes(StandardCharsets.UTF_8));}}
    static void mark(File f,String s){try(FileOutputStream o=new FileOutputStream(f,true)){o.write((SystemClock.elapsedRealtime()+" "+s+"\n").getBytes(StandardCharsets.UTF_8));}catch(IOException ignored){}}
    static void copy(InputStream i,OutputStream o,long max)throws IOException {byte[] b=new byte[32768];int n;long t=0;while((n=i.read(b))!=-1){t+=n;if(t>max)throw new IOException("Size limit");o.write(b,0,n);}}
    static String read(File f,int max)throws IOException {if(!f.isFile())return "";try(InputStream i=new FileInputStream(f);ByteArrayOutputStream o=new ByteArrayOutputStream()){copy(i,o,max);return new String(o.toByteArray(),StandardCharsets.UTF_8);}}
    static String sha(File f)throws Exception {MessageDigest d=MessageDigest.getInstance("SHA-256");try(InputStream i=new FileInputStream(f)){byte[] b=new byte[8192];int n;while((n=i.read(b))!=-1)d.update(b,0,n);}StringBuilder s=new StringBuilder();for(byte b:d.digest())s.append(String.format(Locale.US,"%02x",b&255));return s.toString();}
    static File start(Context c)throws Exception {
        File s=new File(directory(c),System.currentTimeMillis()+"-"+UUID.randomUUID().toString().substring(0,8));
        if(!s.mkdirs())throw new IOException("Cannot create private series");
        File f=new File(s,"fixture.nds");
        try(InputStream i=c.getAssets().open("nds041-fill.nds");FileOutputStream o=new FileOutputStream(f)){copy(i,o,131072);}
        if(f.length()!=131072||!FIXTURE_SHA.equals(sha(f)))throw new IOException("Incorrect independent fixture");
        write(new File(s,"device.txt"),"043 independent Android renderer A/B\nManufacturer="+Build.MANUFACTURER+"\nModel="+Build.MODEL+"\nAndroid="+Build.VERSION.RELEASE+" SDK="+Build.VERSION.SDK_INT+"\nABI="+Arrays.toString(Build.SUPPORTED_ABIS)+"\nThermal_initial="+thermal(c)+"\nFixture_sha="+FIXTURE_SHA+"\nOrder="+Arrays.toString(ORDER)+"\n");
        return s;
    }
    static File prepareRun(File s,int i)throws IOException {
        File r=new File(s,runName(i));if(!r.mkdir())throw new IOException("Run already exists");
        write(new File(r,"fixture.toml"),"# Independent fixture; no title config or external saves\n");return r;
    }
    static boolean nativeComplete(File r) {
        try{String exit=read(new File(r,"exit.txt"),4096), log=read(new File(r,"runtime.log"),2*1024*1024);
            return exit.trim().equals("runtime_exit=0")&&log.contains("[nds040-end] frames=960 ")&&log.contains("[sdl] soak: frames=960 ")&&log.contains("queue_errors=0");
        }catch(IOException e){return false;}
    }
    static boolean complete(File r) {
        try{return nativeComplete(r)&&read(new File(r,"lifecycle.txt"),65536).contains("NORMAL_EXIT")&&!read(new File(r,"lifecycle.txt"),65536).contains("INTERRUPTED")&&new File(r,"device-end.txt").isFile();}
        catch(IOException e){return false;}
    }
    static String summary(File s) {
        StringBuilder b=new StringBuilder();int n=0;
        for(int i=0;i<6;i++){File r=new File(s,runName(i));if(!r.exists())continue;
            boolean ok=complete(r);if(ok)n++;
            b.append(i+1).append(". ").append(ORDER[i]).append(ok?" — complete":" — incomplete").append("\n");
        }
        return n+"/6 complete\n"+b;
    }
    static void add(ZipOutputStream z,File f,String name)throws IOException{if(!f.isFile())return;z.putNextEntry(new ZipEntry(name));try(InputStream i=new FileInputStream(f)){copy(i,z,2L*1024*1024);}z.closeEntry();}
    static File bundle(Context c,File s,String observations)throws IOException{
        File out=new File(c.getCacheDir(),"NDS043-Renderer-Report.zip"),tmp=new File(c.getCacheDir(),"NDS043-Renderer-Report.tmp");
        try(ZipOutputStream z=new ZipOutputStream(new FileOutputStream(tmp))){
            z.putNextEntry(new ZipEntry("summary.txt"));z.write((summary(s)+"\nObservations: "+observations+"\n").getBytes(StandardCharsets.UTF_8));z.closeEntry();
            for(String name:new String[]{"device.txt","series.log"})add(z,new File(s,name),name);
            for(int i=0;i<6;i++){File r=new File(s,runName(i));for(String n:new String[]{"device-start.txt","device-end.txt","lifecycle.txt","exit.txt","runtime.log"})add(z,new File(r,n),runName(i)+"/"+n);}
        }
        if(out.exists()&&!out.delete())throw new IOException("Cannot replace report");
        if(!tmp.renameTo(out))throw new IOException("Cannot finalize report");return out;
    }
}
