package org.finalfade.bpop;

import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.HapticFeedbackConstants;
import android.graphics.drawable.GradientDrawable;
import android.widget.LinearLayout;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.RelativeLayout;
import android.widget.Toast;
import android.widget.TextView;
import org.libsdl.app.SDLActivity;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

public final class GameActivity extends SDLActivity {
    private static final int EXPORT = 20;
    private boolean nativeReady, menuOpen, closing;
    private SharedPreferences prefs;
    private File exportFile;
    private LinearLayout toolbar;
    private Button pan, inspect, next, fit, menu;
    private int tool;
    private boolean submenuOpen;
    // Stored values match ScreenSize in mobile_layout.h.
    private static final String[] SIZES = {"Maximum bottom", "Larger bottom",
            "Standard (default)", "Balanced", "Equal screens"};
    private int screenSize() {
        int size=prefs.getInt("screen_size",2);
        return size>=0 && size<SIZES.length ? size : 2;
    }
    private static final int FIT=6, NEXT=7, PAN=8, INSPECT=9, NORMAL=10, CANCEL=11;
    private final Handler handler = new Handler();
    // Optional Android thermal severity (not a temperature). Keep bounded
    // change history in memory and include it only with a manual log export.
    private final long sessionStart = android.os.SystemClock.elapsedRealtime();
    private final java.util.ArrayDeque<String> thermalChanges = new java.util.ArrayDeque<>();
    private int previousThermal = -1;
    private final Runnable sampleThermal = new Runnable() {
        @Override public void run() {
            if (!nativeReady || closing || Build.VERSION.SDK_INT < 29) return;
            try {
                android.os.PowerManager power = getSystemService(android.os.PowerManager.class);
                if (power == null) return;
                int level = power.getCurrentThermalStatus();
                if (level != previousThermal) {
                    long seconds = (android.os.SystemClock.elapsedRealtime() - sessionStart) / 1000;
                    if (thermalChanges.size() >= 128) thermalChanges.removeFirst();
                    thermalChanges.addLast("[mobile-thermal] elapsed_s=" + seconds + " status=" + level + "\n");
                    previousThermal = level;
                }
                handler.postDelayed(this, 15000);
            } catch (RuntimeException unavailable) {
                // Diagnostics must never prevent gameplay on an OEM build.
            }
        }
    };
    private static native void nativeConfigure(float density, int left, int top, int right, int bottom, boolean big, boolean touch, boolean longInspect, int size);
    private static native void nativeCommand(int command);
    private static native void nativeAudioMode(boolean classic);
    private boolean classicAudio() { return prefs.getBoolean("classic_audio",true); }
    private static native String nativeStatus();
    private static native int nativeHint(int[] bounds);
    private TextView hint;
    private final int[] box = new int[6];
    private int lastHint;
    private final Runnable refreshHint = new Runnable() {
        @Override public void run() {
            if (!nativeReady || closing || hint==null) return;
            int code = !menuOpen && touchMode() && prefs.getBoolean("tips",true)
                    ? nativeHint(box) : 0;
            // Ignore a stale renderer snapshot while folding or rotating.
            if (box[4]!=mLayout.getWidth() || box[5]!=mLayout.getHeight() ||
                    box[2]<dp(70) || box[3]<dp(24)) code=0;
            if (code!=lastHint) {
                String message=TouchHints.message(code);
                hint.setVisibility(message.isEmpty()?View.GONE:View.VISIBLE);
                if (!message.isEmpty()) hint.setText("Touch  ·  "+message);
                lastHint=code;
            }
            if (code>0) {
                int width=Math.min(dp(460),box[2]);
                int height=Math.min(dp(112),box[3]);
                int x=box[0]+(box[2]-width)/2,y=box[1]+(box[3]-height)/2;
                RelativeLayout.LayoutParams lp=(RelativeLayout.LayoutParams)hint.getLayoutParams();
                if (lp.leftMargin!=x || lp.topMargin!=y || lp.width!=width || lp.height!=height) {
                    lp.leftMargin=x;lp.topMargin=y;lp.width=width;lp.height=height;
                    hint.setLayoutParams(lp);
                }
            }
            handler.postDelayed(this,100);
        }
    };

    @Override protected String[] getLibraries() { return new String[]{"SDL2", "main"}; }
    @Override protected String[] getArguments() {
        String root = getFilesDir().getAbsolutePath();
        return new String[]{"--rom", root + "/game.nds", "--config", root + "/game.toml",
            "--freebios", "--generated-firmware", "--boot", "direct", "--interactive",
            "--save-path", root + "/game.sav", "--savestate-dir", root + "/states",
            "--diagnostics", "off", "--no-coverage-manifest", "--rtc-host"};
    }

    @Override public void onCreate(Bundle state) {
        prefs = getSharedPreferences("game", MODE_PRIVATE);
        if (!SetupActivity.ready(this)) {
            super.onCreate(state);
            startActivity(new Intent(this, SetupActivity.class));
            finish();
            return;
        }
        try {
            new File(getFilesDir(), "states").mkdirs();
            try (InputStream in = getAssets().open("game.toml");
                 OutputStream out = new FileOutputStream(new File(getFilesDir(), "game.toml"))) {
                byte[] buf = new byte[8192]; int n;
                while ((n = in.read(buf)) != -1) out.write(buf, 0, n);
            }
        } catch (Exception error) {
            super.onCreate(state);
            new AlertDialog.Builder(this).setMessage("Could not prepare the game: " + error.getMessage())
                .setPositiveButton("Close", (d, w) -> finish()).show();
            return;
        }
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams attributes = getWindow().getAttributes();
            attributes.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(attributes);
        }
        super.onCreate(state);
        if (mBrokenLibraries) return;
        nativeReady = true;
        nativeAudioMode(classicAudio());
        toolbar = new LinearLayout(this);
        toolbar.setGravity(Gravity.CENTER);
        pan = action("Pan", "Toggle map scrolling", PAN);
        inspect = action("Inspect", "Toggle unit and terrain inspection", INSPECT);
        next = action("Next unit", "Select the next ready unit", NEXT);
        fit = action("Fit", "Reset zoom, focus and tools", FIT);
        menu = action("Menu", "Open menu and touch guide", 0);
        RelativeLayout.LayoutParams row = new RelativeLayout.LayoutParams(-1, dp(48));
        row.addRule(RelativeLayout.ALIGN_PARENT_RIGHT);
        mLayout.addView(toolbar, row);
        hint = new TextView(this);
        hint.setVisibility(View.GONE);
        hint.setGravity(Gravity.CENTER);
        hint.setClickable(false);
        hint.setFocusable(false);
        hint.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        hint.setTextColor(0xffffe4ad);
        hint.setPadding(dp(9),dp(3),dp(9),dp(3));
        hint.setIncludeFontPadding(false);
        hint.setAutoSizeTextTypeUniformWithConfiguration(9,16,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        GradientDrawable background = new GradientDrawable();
        background.setCornerRadius(dp(12));
        background.setStroke(dp(1),0xff987238);
        background.setColor(0xff211c16);
        hint.setBackground(background);
        mLayout.addView(hint,new RelativeLayout.LayoutParams(1,1));
        chooseTool(NORMAL);
        mLayout.setOnApplyWindowInsetsListener((v, insets) -> { configure(insets); return insets; });
        mLayout.addOnLayoutChangeListener((v, l, t, r, b, oldL, oldT, oldR, oldB) -> configure(mLayout.getRootWindowInsets()));
        immersive();
        mLayout.requestApplyInsets();
        configure(mLayout.getRootWindowInsets());
    }
    private boolean touchMode() { return prefs.getBoolean("touch_mode", true); }
    private boolean longInspect() { return prefs.getBoolean("hold_inspect", true); }
    private void style(Button button, boolean active) {
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(active ? 0xffe7c281 : 0xff171c21);
        bg.setStroke(dp(1), active ? 0xffffdfab : 0xff504433);
        bg.setCornerRadius(dp(11));
        button.setBackground(bg);
        button.setTextColor(active ? 0xff171209 : 0xfff9e4be);
        button.setSelected(active);
    }
    private Button action(String title, String desc, int cmd) {
        Button b = new Button(this);
        b.setText(title);
        b.setAllCaps(false);
        b.setContentDescription(desc);
        b.setTextSize(14);
        b.setSingleLine();
        b.setMinWidth(0);
        b.setMinimumWidth(0);
        b.setMinHeight(0);
        b.setMinimumHeight(0);
        b.setPadding(dp(2),0,dp(2),0);
        b.setAutoSizeTextTypeUniformWithConfiguration(9,14,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        style(b,false);
        LinearLayout.LayoutParams cell = new LinearLayout.LayoutParams(0,-1,
            cmd==NEXT || cmd==INSPECT ? 1.25f : cmd==FIT ? .8f : 1f);
        cell.setMargins(dp(2),dp(2),dp(2),dp(2));
        toolbar.addView(b,cell);
        b.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
            if (cmd==0) showMenu();
            else if (cmd==PAN || cmd==INSPECT) chooseTool(cmd==tool ? NORMAL : cmd);
            else { chooseTool(NORMAL); nativeCommand(cmd); }
        });
        return b;
    }
    private void chooseTool(int value) {
        if (tool==value) return;
        tool=value;
        style(pan,tool==PAN);
        style(inspect,tool==INSPECT);
        nativeCommand(value);
    }
    @Override public boolean dispatchTouchEvent(MotionEvent e) {
        // SDL normally translates cancellation into a regular lift, which
        // could deposit a card or confirm a pending tap during a fold.
        if (nativeReady && e.getActionMasked()==MotionEvent.ACTION_CANCEL) nativeCommand(CANCEL);
        return super.dispatchTouchEvent(e);
    }
    private int dp(int value) { return Math.round(value * getResources().getDisplayMetrics().density); }
    private void immersive() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
            View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN |
            View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }
    private void configure(WindowInsets insets) {
        if (!nativeReady) return;
        int l = 0, t = 0, r = 0, b = 0;
        if (insets != null) {
            if (Build.VERSION.SDK_INT >= 30) {
                android.graphics.Insets safe = insets.getInsets(WindowInsets.Type.displayCutout() | WindowInsets.Type.systemBars());
                l = safe.left; t = safe.top; r = safe.right; b = safe.bottom;
            } else {
                l = insets.getSystemWindowInsetLeft(); t = insets.getSystemWindowInsetTop();
                r = insets.getSystemWindowInsetRight(); b = insets.getSystemWindowInsetBottom();
                if (insets.getDisplayCutout() != null) {
                    l = Math.max(l, insets.getDisplayCutout().getSafeInsetLeft());
                    t = Math.max(t, insets.getDisplayCutout().getSafeInsetTop());
                    r = Math.max(r, insets.getDisplayCutout().getSafeInsetRight());
                    b = Math.max(b, insets.getDisplayCutout().getSafeInsetBottom());
                }
            }
        }
        boolean touch=touchMode();
        nativeConfigure(getResources().getDisplayMetrics().density,l,t,r,b,
                prefs.getBoolean("big_screen",true),touch,longInspect(),screenSize());
        if (toolbar==null) return;
        for (Button btn : new Button[]{pan,inspect,next,fit}) btn.setVisibility(touch?View.VISIBLE:View.GONE);
        RelativeLayout.LayoutParams p = (RelativeLayout.LayoutParams)toolbar.getLayoutParams();
        int width=mLayout.getWidth();
        int pad=touch ? Math.max(dp(6),(width-l-r-dp(520))/2) : dp(6);
        int h=dp(touch?48:40), w=touch?-1:dp(80);
        if (p.topMargin!=t+dp(2) || p.leftMargin!=l+pad || p.rightMargin!=r+pad || p.height!=h || p.width!=w) {
            p.topMargin=t+dp(2);p.leftMargin=l+pad;p.rightMargin=r+pad;
            p.height=h;p.width=w;
            toolbar.setLayoutParams(p);
        }
    }
    @Override public void onConfigurationChanged(Configuration config) {
        super.onConfigurationChanged(config);
        if (nativeReady) { immersive(); configure(mLayout.getRootWindowInsets()); }
    }
    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused && nativeReady && !menuOpen) immersive();
    }
    @Override protected void onPause() {
        resumed=false;
        handler.removeCallbacks(refreshHint);
        if (hint!=null) { hint.setVisibility(View.GONE);lastHint=0; }
        if (nativeReady) { chooseTool(NORMAL); nativeCommand(1); }
        handler.removeCallbacks(sampleThermal);
        super.onPause();
    }
    @Override protected void onResume() {
        super.onResume();
        resumed=true;
        handler.removeCallbacks(sampleThermal);
        if (nativeReady && !closing) handler.post(sampleThermal);
        if (nativeReady && !menuOpen && !closing) { nativeCommand(0); immersive(); }
        handler.removeCallbacks(refreshHint);
        if (nativeReady && !closing) handler.post(refreshHint);
    }
    @Override public void onBackPressed() { showMenu(); }
    private void showMenu() {
        if (!nativeReady || menuOpen || closing) return;
        menuOpen = true;
        chooseTool(NORMAL);
        nativeCommand(1);
        boolean big = prefs.getBoolean("big_screen", true);
        boolean tips = prefs.getBoolean("tips",true);
        boolean touch=touchMode();
        String[] items = {"Resume", touch ? "Show original DS controls" : "Use touch controls",
                "Quick save", "Load quick save", "Save backups", "Export runtime log",
                "Touch guide", touch ? (longInspect() ? "Use normal holds for cards" : "Enable long press to inspect") :
                (big ? "Move controls below screens" : "Use side controls when wide"),
                tips ? "Hide tutorial touch hints" : "Show tutorial touch hints",
                "Audio · " + (classicAudio() ? "Classic" : "Natural"), "Exit game"};
        java.util.List<String> choices = new java.util.ArrayList<>(java.util.Arrays.asList(items));
        if (touch) choices.add(1,"Screen size · "+SIZES[screenSize()]);
        new AlertDialog.Builder(this).setTitle("Battles of Prince of Persia")
            .setItems(choices.toArray(new String[0]), (dialog, which) -> {
                if (touch && which==1) { showScreenSize(); return; }
                if (touch && which>1) --which;
                if (which == 1) {
                    prefs.edit().putBoolean("touch_mode", !touch).apply();
                    configure(mLayout.getRootWindowInsets());
                } else if (which == 2 || which == 3) {
                    runSave(which);
                } else if (which == 4) showBackups();
                else if (which == 5) export("runtime.log", "Battles_of_Prince_of_Persia_Runtime.txt");
                else if (which == 6) showGuide();
                else if (which == 7) {
                    if (touch) prefs.edit().putBoolean("hold_inspect", !longInspect()).apply();
                    else prefs.edit().putBoolean("big_screen", !big).apply();
                    configure(mLayout.getRootWindowInsets());
                } else if (which == 8) {
                    prefs.edit().putBoolean("tips",!tips).apply();
                } else if (which == 9) showAudioMode();
                else if (which == 10) { closing = true; nativeCommand(5); }
            }).setOnDismissListener(d -> {
                if (submenuOpen) return;
                menuOpen = false;
                if (!closing) { nativeCommand(0); immersive(); }
            }).show();
    }
    private void closeSubmenu() {
        submenuOpen=false;
        menuOpen=false;
        if (!closing && nativeReady && resumed) { nativeCommand(0); immersive(); }
    }
    private void showAudioMode() {
        submenuOpen=true;
        String[] options = {
            "Natural · Original speed, may cut out under load",
            "Classic (default) · Smooth short gaps"
        };
        new AlertDialog.Builder(this).setTitle("Audio")
            .setSingleChoiceItems(options,classicAudio()?1:0,(dialog,which) -> {
                boolean classic=which==1;
                prefs.edit().putBoolean("classic_audio",classic).apply();
                nativeAudioMode(classic);
                dialog.dismiss();
            }).setOnDismissListener(d -> closeSubmenu()).show();
    }
    private void showScreenSize() {
        submenuOpen=true;
        new AlertDialog.Builder(this).setTitle("Screen size")
            .setSingleChoiceItems(SIZES,screenSize(),(dialog,which) -> {
                prefs.edit().putInt("screen_size",which).apply();
                configure(mLayout.getRootWindowInsets());
                nativeCommand(FIT);
                dialog.dismiss();
            }).setNegativeButton("Cancel",null)
            .setOnDismissListener(d -> closeSubmenu()).show();
    }
    private void showGuide() {
        submenuOpen=true;
        new AlertDialog.Builder(this).setTitle("Touch guide").setMessage(
            "Tap to choose. Drag units to squares and cards to Give Orders, Preview Effect or Play Effect. Use the game’s own icons to confirm, cancel, face, shoot, pass or end a turn.\n\n" +
            "Drag with two fingers to move the map. Or tap Pan, then hold toward an edge to scroll. Tap Pan again to return to play.\n\n" +
            "Tap Inspect, then tap units or terrain. Repeat on a unit to cycle ranges. Tap Inspect again to finish. Long press also inspects when enabled. Next unit selects a ready unit.\n\n" +
            "Swipe across the upper screen for more info pages. Tap it to enlarge or restore. On narrow screens, drag the enlarged view to read it.\n\n" +
            "Pinch the lower screen to zoom. While zoomed, drag two fingers to reposition the view. Choose Screen size in Menu to change the split. Fit restores your chosen sizes and clears tools.\n\n" +
            "Menu or Android Back opens saves and settings. Switch to original DS controls here at any time.")
            .setPositiveButton("Resume",null).setOnDismissListener(d -> closeSubmenu()).show();
    }
    // Commands 12 through 16 match the ordered bits in mobile_quicksave.h.
    private static final int IMPORT=12, UNDO=13, SLOT=14, POSITION=15, CARTRIDGE=16;
    private static final int OPEN_BACKUP=21, SAVE_BACKUP=22;
    private int pendingDocument;
    private boolean resumed;

    private void showBackups() {
        submenuOpen=true;
        String[] labels={"Back up current position (.nss)", "Export quick save · slot 1 (.nss)",
                "Import quick save (.nss)", "Restore pre-import position", "Export in-game save (.sav)"};
        int[] commands={POSITION,SLOT,IMPORT,UNDO,CARTRIDGE};
        new AlertDialog.Builder(this).setTitle("Save backups")
            .setItems(labels,(dialog,index) -> {
                int cmd=commands[index];
                if (cmd==IMPORT || cmd==UNDO) confirmRestore(cmd);
                else runSave(cmd);
            }).setNegativeButton("Cancel",(d,w)->closeSubmenu())
            .setOnCancelListener(d->closeSubmenu()).show();
    }

    private void confirmRestore(int cmd) {
        boolean importing=cmd==IMPORT;
        new AlertDialog.Builder(this).setTitle(importing ? "Import quick save?" : "Restore pre-import position?")
            .setMessage((importing
                ? "Choose a trusted .nss file. Loading it replaces the previous recovery point with your current position."
                : "Return to the position just before your last import. Unsaved play since then will be lost.")
                + " Slot 1 stays unchanged until you use Quick save.")
            .setPositiveButton(importing ? "Choose file" : "Restore",(d,w)->{
                if (importing) openDocument(IMPORT);
                else runSave(UNDO);
            }).setNegativeButton("Cancel",(d,w)->closeSubmenu())
            .setOnCancelListener(d->closeSubmenu()).show();
    }

    private void finishSave(String message) {
        pendingDocument=0;
        if (message!=null) Toast.makeText(this,message,Toast.LENGTH_LONG).show();
        closeSubmenu();
    }

    private void runSave(int cmd) {
        // Serialize commands until the game thread acknowledges the operation.
        submenuOpen=true;
        nativeCommand(cmd);
        pollSave(cmd,0);
    }

    private void pollSave(int cmd,int tries) {
        handler.postDelayed(()->{
            if (!nativeReady || closing || isFinishing()) return;
            if (!resumed) { pollSave(cmd,tries); return; }
            String status=nativeStatus();
            if (status.isEmpty()) {
                if (tries<300) pollSave(cmd,tries+1);
                else finishSave("No save confirmation received. Check your progress.");
                return;
            }
            if (cmd==IMPORT) scratch(IMPORT).delete();
            if (cmd>=SLOT && status.startsWith("OK ")) openDocument(cmd);
            else finishSave(status.startsWith("OK ") ? status.substring(3) : status);
        },100);
    }

    private File scratch(int cmd) {
        return new File(getFilesDir(),"states/"+(cmd==IMPORT ? "incoming.nss" :
                cmd==CARTRIDGE ? "outgoing.sav" : "outgoing.nss"));
    }

    private void openDocument(int cmd) {
        pendingDocument=cmd;
        boolean importing=cmd==IMPORT;
        Intent intent=new Intent(importing ? Intent.ACTION_OPEN_DOCUMENT : Intent.ACTION_CREATE_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType(importing ? "*/*" : "application/octet-stream");
        if (!importing) {
            String label=cmd==CARTRIDGE ? "game" : cmd==SLOT ? "slot1" : "position";
            String date=new java.text.SimpleDateFormat("yyyyMMdd-HHmmss",java.util.Locale.US).format(new java.util.Date());
            intent.putExtra(Intent.EXTRA_TITLE,"BPOP-"+label+"-"+date+(cmd==CARTRIDGE ? ".sav" : ".nss"));
        }
        try { startActivityForResult(intent,importing ? OPEN_BACKUP : SAVE_BACKUP); }
        catch (RuntimeException e) {
            if (!importing) scratch(cmd).delete();
            finishSave("Could not open the Android file picker.");
        }
    }

    private void transferDocument(int request,int result,Intent data) {
        final int cmd=pendingDocument;
        pendingDocument=0;
        if (cmd==0 || (cmd==IMPORT)!=(request==OPEN_BACKUP)) return;
        final File file=scratch(cmd);
        if (result!=RESULT_OK || data==null || data.getData()==null) {
            file.delete();
            finishSave(null);
            return;
        }
        android.net.Uri uri=data.getData();
        Toast.makeText(this,cmd==IMPORT ? "Checking backup…" : "Saving backup…",Toast.LENGTH_SHORT).show();
        new Thread(()->{
            try (InputStream in=cmd==IMPORT ? getContentResolver().openInputStream(uri) : new FileInputStream(file);
                 OutputStream out=cmd==IMPORT ? new FileOutputStream(file) : getContentResolver().openOutputStream(uri,"wt")) {
                SaveTransfer.copy(in,out,cmd!=CARTRIDGE);
            } catch (Exception e) {
                file.delete();
                handler.post(()->{
                    if (nativeReady && !closing) finishSave("Backup failed. "+e.getMessage());
                });
                return;
            }
            if (cmd!=IMPORT) file.delete();
            handler.post(()->{
                if (!nativeReady || closing || isFinishing()) return;
                if (cmd==IMPORT) runSave(IMPORT);
                else finishSave("Backup exported.");
            });
        },"SaveTransfer").start();
    }
    private void export(String source, String name) {
        File file = new File(getFilesDir(), source);
        if (!file.isFile()) { Toast.makeText(this, "No " + source + " is available yet.", Toast.LENGTH_LONG).show(); return; }
        exportFile = file;
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT).setType("application/octet-stream")
            .addCategory(Intent.CATEGORY_OPENABLE).putExtra(Intent.EXTRA_TITLE, name);
        startActivityForResult(intent, EXPORT);
    }
    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request==OPEN_BACKUP || request==SAVE_BACKUP) {
            transferDocument(request,result,data);
            return;
        }
        if (request != EXPORT || result != RESULT_OK || data == null || exportFile == null) return;
        try (InputStream in = new FileInputStream(exportFile);
             OutputStream out = getContentResolver().openOutputStream(data.getData())) {
            if (out == null) throw new Exception("Could not open the destination.");
            byte[] buffer = new byte[65536]; int count;
            while ((count = in.read(buffer)) != -1) out.write(buffer, 0, count);
            if ("runtime.log".equals(exportFile.getName())) {
                for (String line : thermalChanges)
                    out.write(line.getBytes(java.nio.charset.StandardCharsets.UTF_8));
            }
            Toast.makeText(this, "Exported.", Toast.LENGTH_SHORT).show();
        } catch (Exception error) { Toast.makeText(this, error.getMessage(), Toast.LENGTH_LONG).show(); }
    }
    @Override protected void onDestroy() {
        handler.removeCallbacksAndMessages(null);
        nativeReady = false;
        super.onDestroy();
    }
}
