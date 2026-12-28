package org.finalfade.nds039lab;
import android.app.Activity;
import android.os.Bundle;
import android.content.*;
import android.net.Uri;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.widget.*;
import java.io.*;

public final class MainActivity extends Activity {
    private static final int SAVE_REPORT=301, PICK_CART=302, PICK_SEED=303;
    private LinearLayout root;private TextView identity,result;private Button cartButton,seedButton,clear,start,share,save;
    private EditText observations;private File latest;private boolean busy=false;
    private final int BG=Color.rgb(15,23,36),CARD=Color.rgb(28,41,56),FG=Color.rgb(233,242,248),MUTED=Color.rgb(162,184,200),TEAL=Color.rgb(88,220,191);
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private TextView text(String s,int size,int color){TextView t=new TextView(this);t.setText(s);t.setTextSize(size);t.setTextColor(color);return t;}
    private void add(android.view.View v,int margin){LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.topMargin=dp(margin);root.addView(v,p);}
    private Button button(String s,boolean main){Button b=new Button(this);b.setText(s);b.setAllCaps(false);b.setTextSize(15);b.setTextColor(main?BG:FG);b.setMinHeight(dp(48));GradientDrawable d=new GradientDrawable();d.setColor(main?TEAL:CARD);d.setCornerRadius(dp(12));b.setBackground(d);return b;}
    @Override public void onCreate(Bundle b){
        super.onCreate(b);getWindow().setStatusBarColor(BG);getWindow().setNavigationBarColor(BG);
        ScrollView sc=new ScrollView(this);sc.setFillViewport(true);sc.setBackgroundColor(BG);
        root=new LinearLayout(this);root.setOrientation(LinearLayout.VERTICAL);root.setPadding(dp(22),dp(20),dp(22),dp(28));sc.addView(root);
        TextView heading=text("NDS Runtime Lab 039",28,FG);heading.setTypeface(Typeface.DEFAULT,Typeface.BOLD);add(heading,0);
        add(text("Local cartridge gameplay and pacing test",16,MUTED),5);
        add(text("Select a raw .nds image you are authorized to use. The lab copies it privately; no existing installed app or its saves are accessed. Generic FreeBIOS direct boot may not support every cartridge.",14,FG),14);
        identity=text("No cartridge selected",14,MUTED);add(identity,16);
        cartButton=button("Select .nds image",true);add(cartButton,8);cartButton.setOnClickListener(v->pick(PICK_CART));
        seedButton=button("Optional: import 8 KiB EEPROM save",false);add(seedButton,8);seedButton.setOnClickListener(v->pick(PICK_SEED));
        clear=button("Remove private cartridge / save copy",false);add(clear,8);clear.setOnClickListener(v->{LabFiles.clearCart(this);refresh();});
        start=button("Start gameplay test",true);add(start,16);start.setOnClickListener(v->{
            try{File f=LabFiles.newSession(this,LabFiles.selected(this));Intent i=new Intent(this,RunActivity.class);i.putExtra(LabFiles.RUN,f.getName());startActivity(i);}
            catch(Exception e){notice(e.getMessage());}
        });
        add(text("Play normally. Tap Mark lag when you notice a slowdown or audio disruption. Tap Finish test when done (10 minute limit). Imported saves are disposable session copies; progress is not retained.",14,MUTED),10);
        result=text("No run yet.",14,FG);add(result,20);
        observations=new EditText(this);observations.setHint("Optional: audio, visual, or gameplay observations");observations.setTextColor(FG);observations.setHintTextColor(MUTED);observations.setMinLines(2);add(observations,10);
        share=button("Share diagnostic report",false);add(share,10);share.setOnClickListener(v->send(false));
        save=button("Save report ZIP",false);add(save,8);save.setOnClickListener(v->send(true));
        add(text("The report contains runtime diagnostics, device data, cartridge hashes and your notes—not the ROM, battery save, or savestates.",12,MUTED),16);
        setContentView(sc);refresh();
    }
    @Override protected void onResume(){super.onResume();refresh();}
    private void notice(String s){Toast.makeText(this,s,Toast.LENGTH_LONG).show();}
    private void pick(int req){Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT);i.setType("application/octet-stream");i.setType("*/*");i.addCategory(Intent.CATEGORY_OPENABLE);startActivityForResult(i,req);}
    private void refresh(){
        if(result==null)return;
        LabFiles.Cart c=LabFiles.selected(this);
        identity.setText(busy?"Copying and verifying selected file…":c==null?"No cartridge selected":"Ready · "+(c.size/(1024*1024.0))+" MiB\nSHA-1: "+c.sha1+"\n"+(c.seed.isFile()?"8 KiB save imported":"No imported save"));
        cartButton.setEnabled(!busy);seedButton.setEnabled(!busy&&c!=null);start.setEnabled(!busy&&c!=null);clear.setEnabled(!busy&&c!=null);
        latest=LabFiles.latest(this);result.setText(latest==null?"No run yet.":LabFiles.stats(latest).summary());share.setEnabled(!busy&&latest!=null);save.setEnabled(!busy&&latest!=null);
    }
    private void send(boolean doc){
        if(latest==null||busy)return;
        File f=latest;String notes=observations.getText().toString();busy=true;refresh();
        new Thread(()->{
            try{LabFiles.bundle(this,f,notes);
                runOnUiThread(()->{busy=false;refresh();
                  if(doc){Intent i=new Intent(Intent.ACTION_CREATE_DOCUMENT);i.setType("application/zip");i.addCategory(Intent.CATEGORY_OPENABLE);i.putExtra(Intent.EXTRA_TITLE,"NDS039-Lab-Report-"+f.getName()+".zip");startActivityForResult(i,SAVE_REPORT);}
                  else{Uri uri=Uri.parse("content://org.finalfade.nds039lab.report/nds039-lab-report.zip");Intent i=new Intent(Intent.ACTION_SEND);i.setType("application/zip");i.putExtra(Intent.EXTRA_STREAM,uri);i.setClipData(ClipData.newRawUri("Diagnostic report",uri));i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);startActivity(Intent.createChooser(i,"Share diagnostic report"));}
                });
            }catch(Exception e){runOnUiThread(()->{busy=false;refresh();notice("Report error: "+e.getMessage());});}
        },"report-writer").start();
    }
    @Override protected void onActivityResult(int req,int code,Intent data){
        super.onActivityResult(req,code,data);
        if(code!=RESULT_OK||data==null||data.getData()==null)return;
        Uri uri=data.getData();
        if(req==PICK_CART||req==PICK_SEED){
            if(busy)return;busy=true;refresh();
            new Thread(()->{
                String message;
                try(InputStream in=getContentResolver().openInputStream(uri)){
                    if(in==null)throw new IOException("Unable to open selected file");
                    if(req==PICK_CART){LabFiles.importCart(this,in);message="Cartridge copied and checked";}
                    else{LabFiles.importSeed(this,LabFiles.selected(this),in);message="Private 8 KiB save copy imported";}
                }catch(Exception e){message="Import failed: "+e.getMessage();}
                final String m=message;runOnUiThread(()->{busy=false;refresh();notice(m);});
            },"cartridge-import").start();
        }else if(req==SAVE_REPORT){
            try(InputStream i=new FileInputStream(new File(getCacheDir(),"nds039-lab-report.zip"));OutputStream o=getContentResolver().openOutputStream(uri,"w")){
                if(o==null)throw new IOException("No output stream");
                LabFiles.copy(i,o,64L*1024*1024);notice("Report saved");
            }catch(Exception e){notice("Save error: "+e.getMessage());}
        }
    }
}
