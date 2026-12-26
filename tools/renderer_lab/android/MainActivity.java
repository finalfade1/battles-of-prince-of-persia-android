package org.finalfade.ndsrecovery032;

import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.os.PowerManager;
import android.os.SystemClock;
import android.graphics.Typeface;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;
import java.util.Arrays;

public final class MainActivity extends Activity {
    private static native String runNative(int trials);
    private static String loadError;
    static {
        try { System.loadLibrary("ndslab"); }
        catch (Throwable t) { loadError=t.toString(); }
    }
    private TextView report;
    private Button run,share,copy;
    private int dp(int n) { return (int)(n*getResources().getDisplayMetrics().density+0.5f); }
    private int thermal() {
        if(Build.VERSION.SDK_INT<29) return -1;
        PowerManager p=(PowerManager)getSystemService(POWER_SERVICE);
        return p==null?-1:p.getCurrentThermalStatus();
    }
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        LinearLayout layout=new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        layout.setPadding(dp(16),dp(16),dp(16),dp(16));
        TextView title=new TextView(this); title.setText("NDS Runtime Recovery Lab");
        title.setTextSize(26); title.setTypeface(null,Typeface.BOLD); layout.addView(title);
        TextView body=new TextView(this); body.setText("027 vs. 030 · two burst sequences per mode\n"
          +"Synthetic 3D geometry only. No game files, firmware, or saves are needed. Keep this app open until it finishes.");
        body.setTextSize(15); body.setPadding(0,dp(8),0,dp(12)); layout.addView(body);
        run=new Button(this);run.setText("Run benchmark");layout.addView(run);
        LinearLayout actions=new LinearLayout(this);
        copy=new Button(this);copy.setText("Copy report");actions.addView(copy,new LinearLayout.LayoutParams(0,dp(56),1));
        share=new Button(this);share.setText("Share report");actions.addView(share,new LinearLayout.LayoutParams(0,dp(56),1));
        layout.addView(actions);
        ScrollView scroll=new ScrollView(this);report=new TextView(this);
        report.setTextSize(12);report.setTypeface(Typeface.MONOSPACE);report.setTextIsSelectable(true);
        report.setPadding(0,dp(8),0,dp(8));scroll.addView(report);
        layout.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        TextView source=new TextView(this);
        source.setText("Generic melonDS rasterizer · GPL-3.0-or-later\nSource: github.com/finalfade1/battles-of-prince-of-persia-android/tree/perf/runtime-032-diagnostics/tools/renderer_lab");
        source.setTextSize(11);layout.addView(source);
        setContentView(layout);
        String previous=getPreferences(MODE_PRIVATE).getString("last_report","");
        report.setText(previous.isEmpty()?"Ready.":previous);
        share.setEnabled(!previous.isEmpty());copy.setEnabled(!previous.isEmpty());
        if(loadError!=null) {run.setEnabled(false);report.setText("Native library load failed: "+loadError);}
        run.setOnClickListener(v->startBenchmark());
        copy.setOnClickListener(v->{
            ClipboardManager clipboard=(ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
            clipboard.setPrimaryClip(ClipData.newPlainText("NDS Runtime Recovery Lab",report.getText()));
            Toast.makeText(this,"Report copied",Toast.LENGTH_SHORT).show();
        });
        share.setOnClickListener(v->{
            Intent i=new Intent(Intent.ACTION_SEND);i.setType("text/plain");
            i.putExtra(Intent.EXTRA_TEXT,report.getText().toString());
            startActivity(Intent.createChooser(i,"Share benchmark report"));
        });
    }
    private void startBenchmark() {
        run.setEnabled(false);share.setEnabled(false);copy.setEnabled(false);
        report.setText("Benchmark running. Please keep the app open and avoid switching apps.");
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(()->{
            long began=SystemClock.elapsedRealtime();int before=thermal();String result;
            try { result=runNative(2); }
            catch(Throwable t) { result="FAIL: "+t; }
            String full="NDS Runtime Recovery Lab / diagnostic 032\n"
              +"Device: "+Build.MANUFACTURER+" "+Build.MODEL+"\n"
              +"Android: "+Build.VERSION.RELEASE+" (SDK "+Build.VERSION.SDK_INT+")\n"
              +"ABI: "+Arrays.toString(Build.SUPPORTED_ABIS)+"\n"
              +"Thermal status (0=none, 6=shutdown, -1=unavailable): "+before+" -> "+thermal()+"\n"
              +"Elapsed ms: "+(SystemClock.elapsedRealtime()-began)+"\n\n"+result;
            runOnUiThread(()->{
                report.setText(full);
                getPreferences(MODE_PRIVATE).edit().putString("last_report",full).apply();
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                run.setEnabled(true);share.setEnabled(true);copy.setEnabled(true);
            });
        },"nds-renderer-lab").start();
    }
}
