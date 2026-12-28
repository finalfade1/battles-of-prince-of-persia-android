package org.finalfade.nds037lab;

import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.view.WindowManager;
import android.util.Log;
import org.libsdl.app.SDLActivity;
import java.io.File;
import java.io.IOException;

public final class RunActivity extends SDLActivity {
    private File session;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private long start,firstSample,stageAt;
    private int stage=0;
    private boolean quitSent=false,resumed=false;
    private static native boolean nativePrepare(String dir);
    private static native boolean nativeCommand(int command);
    @Override protected String[] getLibraries() { return new String[]{"SDL2","nds_generic037","nds_lab_bridge"}; }
    @Override protected String getMainFunction() { return "lab_main"; }
    @Override protected void onCreate(Bundle state) {
        try {session=LabFiles.session(this,getIntent().getStringExtra(LabFiles.RUN));}
        catch(IOException e) {Log.e("NDS037","Invalid test session",e);}
        super.onCreate(state);
        if(session==null||mBrokenLibraries) {
            if(session!=null)LabFiles.append(new File(session,"timeline.txt"),"SDL native library load failed");
            finish();return;
        }
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        start=SystemClock.elapsedRealtime();
        LabFiles.append(new File(session,"timeline.txt"),"Activity created; automatic sequence pending");
        handler.postDelayed(tick,1000);
    }
    @Override protected void onResume(){ super.onResume();resumed=true; }
    @Override protected void onPause(){
        if(resumed&&session!=null)LabFiles.append(new File(session,"timeline.txt"),"Activity paused; run might be interrupted");
        resumed=false;super.onPause();
    }
    @Override protected String[] getArguments() {
        if(session==null||!nativePrepare(session.getAbsolutePath())) {
            if(session!=null)LabFiles.append(new File(session,"timeline.txt"),"Native log preparation failed");
            return new String[]{"--help"};
        }
        String base=session.getAbsolutePath();
        return new String[]{"--interactive","--freebios","--boot","direct","--generated-firmware",
            "--identity-mac","02:00:00:36:00:01","--rom",base+"/fixture.nds","--config",base+"/fixture.toml","--no-save",
            "--network","off","--wfc","off","--local-wireless","off","--no-coverage-manifest",
            "--diagnostics","on","--diagnostics-dir",base+"/diagnostics","--diagnostics-interval-ms","1000",
            "--savestate-dir",base+"/states","--runtime-settings-path",base+"/settings.toml",
            "--screen-layout","stacked","--fullscreen","off","--adaptive-widescreen","none",
            "--internal-resolution","1","--supersampling","1","--texture-upscale","1",
            "--antialiasing","0","--frame-interpolation","off","--performance-governor","off"};
    }
    private void mark(String text){LabFiles.append(new File(session,"timeline.txt"),text);}
    private final Runnable tick=new Runnable(){public void run(){
        if(isFinishing()||session==null||quitSent)return;
        long now=SystemClock.elapsedRealtime();
        LabFiles.Stats stats=LabFiles.stats(session,false);
        if(stats.intervals>0&&firstSample==0){firstSample=now;stageAt=now;mark("First performance sample observed");}
        if(firstSample!=0&&resumed) {
            long age=now-stageAt;
            if(stage==0&&age>=5000&&nativeCommand(1)){stage=1;stageAt=now;mark("Requested save 1");}
            else if(stage==1&&(stats.saves+stats.saveFailures>=1||age>=10000)&&age>=4500&&nativeCommand(2)){
                stage=2;stageAt=now;mark("Requested load 1");}
            else if(stage==2&&(stats.loads+stats.loadFailures>=1||age>=10000)&&age>=6000&&nativeCommand(1)){
                stage=3;stageAt=now;mark("Requested save 2");}
            else if(stage==3&&(stats.saves+stats.saveFailures>=2||age>=10000)&&age>=4500&&nativeCommand(2)){
                stage=4;stageAt=now;mark("Requested load 2");}
            else if(stage==4&&(stats.loads+stats.loadFailures>=2||age>=10000)&&age>=6500&&nativeCommand(3)){
                quitSent=true;mark("Automatic run complete; requested clean exit; thermal="+LabFiles.thermal(RunActivity.this));return;}
        }
        if(now-start>=100000) {
            mark("100 second safety timeout; thermal="+LabFiles.thermal(RunActivity.this));
            quitSent=true;
            if(!nativeCommand(3))finish();
            return;
        }
        handler.postDelayed(this,600);
    }};
    @Override protected void onDestroy(){
        handler.removeCallbacks(tick);
        if(session!=null)mark("Activity destroyed; thermal="+LabFiles.thermal(this));
        super.onDestroy();
        // This Activity is in a dedicated private process. Reset all static
        // emulator/SDL state before another session starts.
        android.os.Process.killProcess(android.os.Process.myPid());
    }
}
