package org.finalfade.nds043lab;
import android.os.*;
import android.content.res.Configuration;
import android.util.DisplayMetrics;
import android.view.WindowManager;
import org.libsdl.app.SDLActivity;
import java.io.*;

public final class RunnerActivity extends SDLActivity {
    private File run,series;
    private int index=-1;
    private boolean resumed=false,quitting=false;
    private long began=0;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private static native boolean nativePrepare(String dir);
    private static native boolean nativeStop();
    @Override protected String[] getLibraries(){
        String v=index>=0&&index<6?Lab.ORDER[index]:"control";
        return new String[]{"SDL2","nds043"+v};
    }
    private void mark(String s){if(run!=null)Lab.mark(new File(run,"lifecycle.txt"),s);}
    private String display(){
        DisplayMetrics m=new DisplayMetrics();getWindowManager().getDefaultDisplay().getRealMetrics(m);
        return "thermal="+Lab.thermal(this)+"\nwidth="+m.widthPixels+"\nheight="+m.heightPixels+"\nrefresh="+getWindowManager().getDefaultDisplay().getRefreshRate()+"\n";
    }
    @Override protected void onCreate(Bundle state){
        try {
            index=getIntent().getIntExtra("index",-1);
            if(index<0||index>=6)throw new IOException("Invalid run index");
            series=Lab.series(this,getIntent().getStringExtra("series"));
            run=new File(series,Lab.runName(index));
            if(!run.isDirectory()||new File(run,"runtime.log").exists())throw new IOException("Invalid or repeated run");
            if(!Lab.FIXTURE_SHA.equals(Lab.sha(new File(series,"fixture.nds"))))throw new IOException("Unexpected fixture");
            Lab.write(new File(run,"device-start.txt"),display());
        }catch(Exception e){run=null;}
        super.onCreate(state);
        if(run==null||mBrokenLibraries){mark("INTERRUPTED library or session preparation failure");finish();return;}
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        began=SystemClock.elapsedRealtime();mark("START variant="+Lab.ORDER[index]);
        handler.postDelayed(watch,1000);
    }
    @Override protected String[] getArguments(){
        if(run==null||!nativePrepare(run.getAbsolutePath())){
            mark("INTERRUPTED native preparation failed");return new String[]{"--help"};
        }
        String p=run.getAbsolutePath();
        return new String[]{"--interactive","--freebios","--boot","direct","--generated-firmware",
            "--identity-mac","02:00:00:36:00:01","--rom",new File(series,"fixture.nds").getAbsolutePath(),
            "--config",p+"/fixture.toml","--runtime-settings-path",p+"/settings.toml","--no-save",
            "--network","off","--local-wireless","off","--wfc","off","--no-coverage-manifest","--diagnostics","off",
            "--screen-layout","stacked","--fullscreen","off","--adaptive-widescreen","none","--internal-resolution","1",
            "--supersampling","1","--texture-upscale","1","--antialiasing","0","--frame-interpolation","off","--performance-governor","off"};
    }
    @Override protected void onResume(){super.onResume();resumed=true;}
    @Override protected void onPause(){
        if(resumed&&run!=null&&!Lab.nativeComplete(run))mark("INTERRUPTED activity paused before native completion");
        resumed=false;super.onPause();
    }
    @Override public void onConfigurationChanged(Configuration c){
        super.onConfigurationChanged(c);if(resumed&&began>0)mark("INTERRUPTED configuration changed during run");
    }
    private final Runnable watch=new Runnable(){public void run(){
        if(isFinishing()||run==null||quitting)return;
        long elapsed=SystemClock.elapsedRealtime()-began;
        if(elapsed>=180000){quitting=true;mark("INTERRUPTED 180s safety timeout");try{if(!nativeStop())finish();}catch(Throwable t){finish();}return;}
        if(elapsed%5000<1100)mark("THERMAL "+Lab.thermal(RunnerActivity.this));
        handler.postDelayed(this,1000);
    }};
    @Override protected void onDestroy(){
        handler.removeCallbacks(watch);
        super.onDestroy();
        if(run!=null){
            try{Lab.write(new File(run,"device-end.txt"),display());}catch(IOException e){mark("INTERRUPTED end metadata failed");}
            if(Lab.nativeComplete(run))mark("NORMAL_EXIT");else mark("INTERRUPTED missing completed capture");
        }
        // Each trial must start with fresh SDL and runtime static state.
        android.os.Process.killProcess(android.os.Process.myPid());
    }
}
