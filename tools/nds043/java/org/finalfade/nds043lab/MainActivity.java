package org.finalfade.nds043lab;
import android.app.Activity;
import android.content.Intent;
import android.os.*;
import android.graphics.Color;
import android.view.WindowManager;
import android.widget.*;
import java.io.*;

public final class MainActivity extends Activity {
    private static final int RUN=43, SAVE=44;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private File series,export;
    private int next=0,thermal=-1;
    private boolean running=false,awaiting=false,foreground=false;
    private TextView status;
    private Button start,save;
    private EditText notes;
    private int dp(int n){return Math.round(getResources().getDisplayMetrics().density*n);}
    private TextView text(String s,int size){TextView v=new TextView(this);v.setText(s);v.setTextSize(size);v.setTextColor(0xffe9f2f8);return v;}
    @Override protected void onCreate(Bundle state){
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setStatusBarColor(0xff0f1724);getWindow().setNavigationBarColor(0xff0f1724);
        ScrollView sc=new ScrollView(this);sc.setFillViewport(true);
        LinearLayout root=new LinearLayout(this);root.setOrientation(LinearLayout.VERTICAL);root.setPadding(dp(20),dp(16),dp(20),dp(16));root.setBackgroundColor(0xff0f1724);sc.addView(root);
        root.addView(text("Renderer A/B",30));
        root.addView(text("Keep your phone unfolded, landscape, and foreground. One tap runs six matched independent workloads. Do not touch the screen while a run is active. Listen for the quiet test tone. This is not your game or a replacement installation.",16));
        start=new Button(this);start.setText("Run all six comparisons");start.setAllCaps(false);root.addView(start);
        status=text("Ready",16);root.addView(status);
        notes=new EditText(this);notes.setTextColor(Color.WHITE);notes.setHintTextColor(0xffb0bec5);notes.setHint("Optional: audio or visual observations");root.addView(notes);
        save=new Button(this);save.setText("Save report ZIP");save.setAllCaps(false);root.addView(save);
        setContentView(sc);
        series=Lab.latest(this);refresh();
        start.setOnClickListener(v->begin());save.setOnClickListener(v->save());
    }
    @Override protected void onResume(){super.onResume();foreground=true;}
    @Override protected void onPause(){foreground=false;super.onPause();}
    private void refresh(){
        if(series!=null)status.setText(Lab.summary(series)+(running?"\nRunning comparison "+(next+1)+" of 6":""));
        start.setEnabled(!running);save.setEnabled(!running&&series!=null);
    }
    private void stop(String reason){running=false;awaiting=false;handler.removeCallbacksAndMessages(null);if(series!=null)Lab.mark(new File(series,"series.log"),reason);refresh();status.append("\n"+reason);}
    private void begin(){
        if(running)return;
        try{thermal=Lab.thermal(this);if(thermal<0||thermal>1){Toast.makeText(this,"Allow phone to cool before testing.",Toast.LENGTH_LONG).show();return;}
            series=Lab.start(this);next=0;running=true;refresh();launch();
        }catch(Exception e){stop("Start failed: "+e.getMessage());}
    }
    private void launch(){
        if(!running)return;
        if(!foreground){stop("Interrupted: tester left the foreground.");return;}
        if(next>=6){stop("All six runs complete. Save the report.");return;}
        if(Lab.thermal(this)!=thermal){stop("Thermal condition changed. Save the partial report; do not compare it as complete.");return;}
        try{Lab.prepareRun(series,next);Lab.mark(new File(series,"series.log"),"launch "+Lab.runName(next));
            awaiting=true;refresh();
            Intent i=new Intent(this,RunnerActivity.class);i.putExtra("series",series.getName());i.putExtra("index",next);startActivityForResult(i,RUN);
        }catch(Exception e){stop("Launch failed: "+e.getMessage());}
    }
    @Override protected void onActivityResult(int req,int code,Intent data){
        super.onActivityResult(req,code,data);
        if(req==RUN&&running&&awaiting){
            awaiting=false;
            handler.postDelayed(()->{
                if(!foreground){stop("Interrupted: tester left the foreground.");return;}
                File r=new File(series,Lab.runName(next));
                if(!Lab.complete(r)){stop("Run "+(next+1)+" incomplete. Save the report.");return;}
                if(Lab.thermal(this)!=thermal){stop("Thermal condition changed. Save the partial report.");return;}
                Lab.mark(new File(series,"series.log"),"complete "+Lab.runName(next));next++;refresh();
                if(next==6){stop("All six runs complete. Save the report.");return;}
                handler.postDelayed(this::launch,2000);
            },3000);
        }else if(req==SAVE&&code==RESULT_OK&&data!=null&&data.getData()!=null&&export!=null){
            try(InputStream i=new FileInputStream(export);OutputStream o=getContentResolver().openOutputStream(data.getData(),"w")){
                if(o==null)throw new IOException("No output stream");Lab.copy(i,o,20L*1024*1024);Toast.makeText(this,"Report saved",Toast.LENGTH_LONG).show();
            }catch(Exception e){Toast.makeText(this,"Save failed: "+e.getMessage(),Toast.LENGTH_LONG).show();}
        }
    }
    private void save(){
        if(series==null||running)return;
        try{export=Lab.bundle(this,series,notes.getText().toString());Intent i=new Intent(Intent.ACTION_CREATE_DOCUMENT);i.setType("application/zip");i.addCategory(Intent.CATEGORY_OPENABLE);i.putExtra(Intent.EXTRA_TITLE,"NDS043-Renderer-Report.zip");startActivityForResult(i,SAVE);}
        catch(Exception e){Toast.makeText(this,"Report error: "+e.getMessage(),Toast.LENGTH_LONG).show();}
    }
    @Override protected void onDestroy(){handler.removeCallbacksAndMessages(null);super.onDestroy();}
}
