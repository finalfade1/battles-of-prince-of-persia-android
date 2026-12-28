package org.finalfade.nds038lab;

import android.app.Activity;
import android.os.Bundle;
import android.content.Intent;
import android.content.ClipData;
import android.net.Uri;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.widget.*;
import java.io.*;

public final class MainActivity extends Activity {
    private static final int SAVE_REPORT=301;
    private LinearLayout root; private TextView result;
    private Button share,save; private Spinner audio,visual;
    private File latest,exportFile;
    private final int BG=Color.rgb(15,23,36),CARD=Color.rgb(28,41,56), FG=Color.rgb(233,242,248), MUTED=Color.rgb(162,184,200), TEAL=Color.rgb(88,220,191);
    private int dp(float v){return Math.round(getResources().getDisplayMetrics().density*v);}
    private TextView text(String s,int size,int color){
        TextView v=new TextView(this);v.setText(s);v.setTextSize(size);v.setTextColor(color);v.setLineSpacing(dp(2),1.08f);return v;
    }
    private void add(LinearLayout l,android.view.View v,int margin){
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.topMargin=dp(margin);l.addView(v,p);
    }
    private Button button(String s,boolean main){
        Button b=new Button(this);b.setText(s);b.setAllCaps(false);b.setTextSize(16);b.setTextColor(main?BG:FG);
        GradientDrawable d=new GradientDrawable();d.setColor(main?TEAL:CARD);d.setCornerRadius(dp(12));b.setBackground(d);
        b.setMinHeight(dp(52));return b;
    }
    private Spinner picker(String[] values){
        Spinner sp=new Spinner(this,Spinner.MODE_DROPDOWN);
        ArrayAdapter<String> ad=new ArrayAdapter<>(this,android.R.layout.simple_spinner_item,values);
        ad.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);sp.setAdapter(ad);return sp;
    }
    @Override public void onCreate(Bundle b){
        super.onCreate(b);
        getWindow().setStatusBarColor(BG);getWindow().setNavigationBarColor(BG);
        ScrollView sc=new ScrollView(this);sc.setFillViewport(true);sc.setBackgroundColor(BG);
        root=new LinearLayout(this);root.setOrientation(LinearLayout.VERTICAL);root.setPadding(dp(22),dp(20),dp(22),dp(28));sc.addView(root);
        TextView tag=text("FINALFADE  /  RUNTIME LAB",12,TEAL);tag.setTypeface(Typeface.MONOSPACE,Typeface.BOLD);add(root,tag,0);
        TextView heading=text("NDS 038",34,FG);heading.setTypeface(Typeface.DEFAULT,Typeface.BOLD);add(root,heading,10);
        add(root,text("Integrated CPU budget sweep",18,MUTED),0);
        add(root,text("Runs eight increasing and recovering guest CPU phases while rendering the same geometric scene and playing the same low-volume tone. No save/load actions are requested. Keep the phone unfolded, app foreground, and listen for interruptions. The runtime stops after 1,980 presented frames.",15,FG),18);
        Button start=button("Start workload sweep",true);add(root,start,20);
        start.setOnClickListener(v->{
            try {File f=LabFiles.newSession(this);Intent i=new Intent(this,RunActivity.class);i.putExtra(LabFiles.RUN,f.getName());startActivity(i);}
            catch(Exception e){Toast.makeText(this,e.toString(),Toast.LENGTH_LONG).show();}
        });
        result=text("No completed run yet.",15,FG);result.setPadding(dp(14),dp(14),dp(14),dp(14));
        GradientDrawable panel=new GradientDrawable();panel.setColor(CARD);panel.setCornerRadius(dp(12));result.setBackground(panel);add(root,result,20);
        add(root,text("What did you hear?",14,MUTED),18);
        audio=picker(new String[]{"Not checked","Steady tone","Broken or warbling tone","No audible tone"});add(root,audio,3);
        add(root,text("What did you see?",14,MUTED),12);
        visual=picker(new String[]{"Not checked","Moving colored triangles","Static or blank screen","Visible glitch or stutter"});add(root,visual,3);
        share=button("Share diagnostic report",false);add(root,share,18);share.setOnClickListener(v->send(false));
        save=button("Save report ZIP",false);add(root,save,10);save.setOnClickListener(v->send(true));
        add(root,text("Independent test app. No title files, no network access, no access to any other app's saves.",12,MUTED),18);
        setContentView(sc);
    }
    @Override protected void onResume(){super.onResume();refresh();}
    private void refresh(){
        if(result==null)return;
        latest=LabFiles.latest(this);
        if(latest==null){result.setText("No run yet.");share.setEnabled(false);save.setEnabled(false);}
        else{result.setText(LabFiles.stats(latest).summary());share.setEnabled(true);save.setEnabled(true);}
    }
    private void send(boolean document){
        if(latest==null)return;
        try {
            exportFile=LabFiles.bundle(this,latest,"Audio: "+audio.getSelectedItem()+"; Visual: "+visual.getSelectedItem());
            if(document){
                Intent i=new Intent(Intent.ACTION_CREATE_DOCUMENT);i.setType("application/zip");i.addCategory(Intent.CATEGORY_OPENABLE);
                i.putExtra(Intent.EXTRA_TITLE,"NDS038-Lab-Report-"+latest.getName()+".zip");startActivityForResult(i,SAVE_REPORT);
            }else{
                Uri uri=Uri.parse("content://org.finalfade.nds038lab.report/nds038-lab-report.zip");
                Intent i=new Intent(Intent.ACTION_SEND);i.setType("application/zip");
                i.putExtra(Intent.EXTRA_STREAM,uri);i.putExtra(Intent.EXTRA_SUBJECT,"NDS Runtime Lab 038");
                i.setClipData(ClipData.newRawUri("Diagnostic report",uri));i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                startActivity(Intent.createChooser(i,"Share test report"));
            }
        }catch(Exception e){Toast.makeText(this,"Report error: "+e,Toast.LENGTH_LONG).show();}
    }
    @Override protected void onActivityResult(int req,int code,Intent data){
        super.onActivityResult(req,code,data);
        if(req==SAVE_REPORT&&code==RESULT_OK&&data!=null&&data.getData()!=null){
            try(InputStream i=new FileInputStream(new File(getCacheDir(),"nds038-lab-report.zip"));
                OutputStream o=getContentResolver().openOutputStream(data.getData(),"w")){
                if(o==null)throw new IOException("No output stream");
                LabFiles.copy(i,o,64L*1024*1024);Toast.makeText(this,"Report saved",Toast.LENGTH_SHORT).show();
            }catch(Exception e){Toast.makeText(this,"Save error: "+e,Toast.LENGTH_LONG).show();}
        }
    }
}
