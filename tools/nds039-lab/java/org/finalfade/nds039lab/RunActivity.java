package org.finalfade.nds039lab;
import android.os.*;
import android.content.res.Configuration;
import android.graphics.Color;
import android.view.*;
import android.widget.*;
import org.libsdl.app.SDLActivity;
import java.io.*;
import java.util.*;

public final class RunActivity extends SDLActivity {
    private File session;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private final boolean[] held=new boolean[12];
    private final Button[] keys=new Button[12];
    private LinearLayout toolbar,left,right;
    private long start,lastThermal;
    private boolean quitSent=false, resumed=false, firstSample=false;
    private static native boolean nativePrepare(String dir);
    private static native boolean nativeCommand(int command);
    private static native boolean nativeKey(int key,boolean down);
    @Override protected String[] getLibraries(){return new String[]{"SDL2","nds_generic037","nds_lab_bridge"};}
    @Override protected String getMainFunction(){return "lab_main";}
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private void mark(String message){if(session!=null)LabFiles.append(new File(session,"timeline.txt"),message);}
    @Override protected void onCreate(Bundle state){
        try{session=LabFiles.session(this,getIntent().getStringExtra(LabFiles.RUN));}catch(IOException ignored){}
        super.onCreate(state);
        if(session==null||mBrokenLibraries){mark("SDL startup failed");finish();return;}
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        start=SystemClock.elapsedRealtime();mark("Activity created; manual local cartridge run");
        setupControls();handler.postDelayed(tick,1000);
    }
    @Override protected String[] getArguments(){
        if(session==null||!nativePrepare(session.getAbsolutePath())){mark("Native log setup failed");return new String[]{"--help"};}
        String base=session.getAbsolutePath();
        String image=LabFiles.read(new File(session,"cartridge-path.txt"),2048);
        ArrayList<String> a=new ArrayList<>(Arrays.asList("--interactive","--freebios","--boot","direct","--generated-firmware",
           "--identity-mac","02:00:00:36:00:01","--rom",image,"--config",base+"/cartridge.toml",
           "--network","off","--wfc","off","--local-wireless","off","--no-coverage-manifest",
           "--diagnostics","on","--diagnostics-dir",base+"/diagnostics","--diagnostics-interval-ms","1000",
           "--savestate-dir",base+"/states","--runtime-settings-path",base+"/settings.toml",
           "--screen-layout","stacked","--fullscreen","off","--adaptive-widescreen","none",
           "--internal-resolution","1","--supersampling","1","--texture-upscale","1",
           "--antialiasing","0","--frame-interpolation","off","--performance-governor","off"));
        if(new File(session,"session.sav").isFile()){a.add("--save-path");a.add(base+"/session.sav");}else a.add("--no-save");
        return a.toArray(new String[0]);
    }
    private void setKey(int key,boolean pressed){
        if(held[key]==pressed)return;
        if(nativeKey(key,pressed)){held[key]=pressed;if(keys[key]!=null)keys[key].setPressed(pressed);}
    }
    private void releaseAll(){for(int k=0;k<held.length;k++)if(held[k])setKey(k,false);}
    private Button button(String label){
        Button b=new Button(this);b.setAllCaps(false);b.setText(label);b.setTextSize(13);b.setPadding(0,0,0,0);b.setMinWidth(0);b.setMinimumWidth(0);
        b.setMinHeight(0);b.setMinimumHeight(0);b.setFocusable(false);return b;
    }
    private Button gameKey(String label,int k){
        Button b=button(label);keys[k]=b;
        b.setOnTouchListener((v,e)->{
            switch(e.getActionMasked()){
                case MotionEvent.ACTION_DOWN:setKey(k,true);return true;
                case MotionEvent.ACTION_UP:case MotionEvent.ACTION_CANCEL:setKey(k,false);return true;
                default:return true;
            }
        });return b;
    }
    private LinearLayout line(){LinearLayout l=new LinearLayout(this);l.setOrientation(LinearLayout.HORIZONTAL);l.setGravity(Gravity.CENTER);return l;}
    private void fill(LinearLayout l,View v){l.addView(v,new LinearLayout.LayoutParams(0,-1,1));}
    private void row(LinearLayout l,View r,int h){l.addView(r,new LinearLayout.LayoutParams(-1,dp(h)));}
    private void setupControls(){
        toolbar=line();toolbar.setBackgroundColor(Color.rgb(22,35,48));
        Button marker=button("Mark lag"), finish=button("Finish test");
        marker.setOnClickListener(v->{mark("USER_MARK lag/stutter");Toast.makeText(this,"Lag marker recorded",Toast.LENGTH_SHORT).show();});
        finish.setOnClickListener(v->stop("User finished"));
        fill(toolbar,marker);fill(toolbar,finish);
        left=new LinearLayout(this);left.setOrientation(LinearLayout.VERTICAL);left.setGravity(Gravity.CENTER);left.setBackgroundColor(Color.rgb(15,23,36));
        right=new LinearLayout(this);right.setOrientation(LinearLayout.VERTICAL);right.setGravity(Gravity.CENTER);right.setBackgroundColor(Color.rgb(15,23,36));
        LinearLayout l1=line(),l2=line(),l3=line(),r1=line(),r2=line(),r3=line();
        fill(l1,gameKey("L",8));fill(l1,gameKey("▲",0));
        fill(l2,gameKey("◀",2));fill(l2,gameKey("▶",3));
        fill(l3,gameKey("Select",11));fill(l3,gameKey("▼",1));
        fill(r1,gameKey("X",6));fill(r1,gameKey("R",9));
        fill(r2,gameKey("Y",7));fill(r2,gameKey("A",4));
        fill(r3,gameKey("B",5));fill(r3,gameKey("Start",10));
        for(LinearLayout p:new LinearLayout[]{l1,l2,l3})row(left,p,44);
        for(LinearLayout p:new LinearLayout[]{r1,r2,r3})row(right,p,44);
        mLayout.addView(toolbar);mLayout.addView(left);mLayout.addView(right);
        // Actual surface geometry is reduced, rather than covering the touchscreen with widgets.
        layoutControls();
        mSurface.requestFocus();
    }
    private void layoutControls(){
        if(toolbar==null)return;
        Configuration c=getResources().getConfiguration();
        int w=c.screenWidthDp,h=c.screenHeightDp;
        boolean side=w>=600||w>h;
        int sideW=Math.min(150,Math.max(100,w/5)),bar=44,bottom=132;
        RelativeLayout.LayoutParams surface=new RelativeLayout.LayoutParams(-1,-1);
        surface.setMargins(dp(side?sideW:0),dp(bar),dp(side?sideW:0),dp(side?0:bottom));
        mSurface.setLayoutParams(surface);
        RelativeLayout.LayoutParams top=new RelativeLayout.LayoutParams(-1,dp(bar));top.addRule(RelativeLayout.ALIGN_PARENT_TOP);toolbar.setLayoutParams(top);
        RelativeLayout.LayoutParams lp=new RelativeLayout.LayoutParams(dp(side?sideW:Math.max(1,w/2)),side?-1:dp(bottom));
        RelativeLayout.LayoutParams rp=new RelativeLayout.LayoutParams(dp(side?sideW:Math.max(1,w/2)),side?-1:dp(bottom));
        lp.addRule(RelativeLayout.ALIGN_PARENT_LEFT);rp.addRule(RelativeLayout.ALIGN_PARENT_RIGHT);
        if(side){lp.topMargin=rp.topMargin=dp(bar);}
        else{lp.addRule(RelativeLayout.ALIGN_PARENT_BOTTOM);rp.addRule(RelativeLayout.ALIGN_PARENT_BOTTOM);}
        left.setLayoutParams(lp);right.setLayoutParams(rp);
    }
    @Override public void onConfigurationChanged(Configuration c){releaseAll();super.onConfigurationChanged(c);layoutControls();mark("Display configuration changed");}
    @Override protected void onResume(){super.onResume();resumed=true;}
    @Override protected void onPause(){releaseAll();if(resumed)mark("Activity paused");resumed=false;super.onPause();}
    @Override public void onBackPressed(){stop("Back pressed");}
    private void stop(String reason){
        if(quitSent)return;
        releaseAll();quitSent=true;mark(reason+"; thermal="+LabFiles.thermal(this));
        if(!nativeCommand(3)){mark("No active SDL event queue; stopping runner");finish();return;}
        // A non-responsive core should not strand the user in a test.
        handler.postDelayed(()->{if(!isFinishing()){mark("Forced stop: runtime did not return within 8 s");finish();}},8000);
    }
    private final Runnable tick=new Runnable(){public void run(){
        if(isFinishing()||session==null||quitSent)return;
        long now=SystemClock.elapsedRealtime();
        if(now-lastThermal>=5000){
            // Sample thermal plus lightweight file presence; never reparse an expanding log during play.
            File[] logs=new File(session,"diagnostics").listFiles(x->x.getName().startsWith("performance-")&&x.length()>0);
            if(!firstSample&&logs!=null&&logs.length>0){firstSample=true;mark("Performance log created");}
            lastThermal=now;mark("Thermal="+LabFiles.thermal(RunActivity.this));
        }
        if(now-start>=600000){stop("10 minute safety limit");return;}
        handler.postDelayed(this,1000);
    }};
    @Override protected void onDestroy(){
        handler.removeCallbacksAndMessages(null);releaseAll();mark("Activity destroyed; thermal="+LabFiles.thermal(this));
        super.onDestroy();android.os.Process.killProcess(android.os.Process.myPid());
    }
}
