package org.finalfade.bpop;

import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.view.Gravity;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.RelativeLayout;
import android.widget.Toast;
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
    private Button menuButton;
    private final Handler handler = new Handler();
    private static native void nativeConfigure(float density, int left, int top, int right, int bottom, boolean big);
    private static native void nativeCommand(int command);
    private static native String nativeStatus();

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
        menuButton = new Button(this);
        menuButton.setText("MENU");
        menuButton.setTextSize(11);
        menuButton.setAlpha(.65f);
        menuButton.setPadding(0, 0, 0, 0);
        menuButton.setMinHeight(0);
        menuButton.setMinimumHeight(0);
        RelativeLayout.LayoutParams menuLayout = new RelativeLayout.LayoutParams(dp(64), dp(36));
        menuLayout.addRule(RelativeLayout.ALIGN_PARENT_RIGHT);
        menuLayout.topMargin = dp(8); menuLayout.rightMargin = dp(8);
        mLayout.addView(menuButton, menuLayout);
        menuButton.setOnClickListener(v -> showMenu());
        mLayout.setOnApplyWindowInsetsListener((v, insets) -> { configure(insets); return insets; });
        mLayout.addOnLayoutChangeListener((v, l, t, r, b, oldL, oldT, oldR, oldB) -> configure(mLayout.getRootWindowInsets()));
        immersive();
        mLayout.requestApplyInsets();
        configure(mLayout.getRootWindowInsets());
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
        nativeConfigure(getResources().getDisplayMetrics().density, l, t, r, b, prefs.getBoolean("big_screen", true));
        if (menuButton != null) {
            RelativeLayout.LayoutParams p = (RelativeLayout.LayoutParams)menuButton.getLayoutParams();
            p.topMargin = t + dp(6); p.rightMargin = r + dp(8);
            if (p.topMargin != menuButton.getTop() || p.rightMargin != mLayout.getWidth()-menuButton.getRight()) menuButton.setLayoutParams(p);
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
        if (nativeReady) nativeCommand(1);
        super.onPause();
    }
    @Override protected void onResume() {
        super.onResume();
        if (nativeReady && !menuOpen && !closing) { nativeCommand(0); immersive(); }
    }
    @Override public void onBackPressed() { showMenu(); }
    private void showMenu() {
        if (!nativeReady || menuOpen || closing) return;
        menuOpen = true;
        nativeCommand(1);
        boolean big = prefs.getBoolean("big_screen", true);
        new AlertDialog.Builder(this).setTitle("Battles of Prince of Persia")
            .setItems(new String[]{"Resume", big ? "Turn big-screen mode off" : "Turn big-screen mode on",
                "Quick save", "Load quick save", "Export game save", "Export runtime log", "Exit game"}, (dialog, which) -> {
                if (which == 1) {
                    prefs.edit().putBoolean("big_screen", !big).apply();
                    configure(mLayout.getRootWindowInsets());
                } else if (which == 2 || which == 3) {
                    nativeCommand(which);
                    pollStatus(0);
                } else if (which == 4) export("game.sav", "Battles_of_Prince_of_Persia.sav");
                else if (which == 5) export("runtime.log", "Battles_of_Prince_of_Persia_Runtime.txt");
                else if (which == 6) { closing = true; nativeCommand(5); }
            }).setOnDismissListener(d -> {
                menuOpen = false;
                if (!closing) { nativeCommand(0); immersive(); }
            }).show();
    }
    private void pollStatus(int tries) {
        handler.postDelayed(() -> {
            if (!nativeReady || isFinishing()) return;
            String status = nativeStatus();
            if (!status.isEmpty()) Toast.makeText(this, status, Toast.LENGTH_LONG).show();
            else if (tries < 30) pollStatus(tries + 1);
        }, 100);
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
        if (request != EXPORT || result != RESULT_OK || data == null || exportFile == null) return;
        try (InputStream in = new FileInputStream(exportFile);
             OutputStream out = getContentResolver().openOutputStream(data.getData())) {
            if (out == null) throw new Exception("Could not open the destination.");
            byte[] buffer = new byte[65536]; int count;
            while ((count = in.read(buffer)) != -1) out.write(buffer, 0, count);
            Toast.makeText(this, "Exported.", Toast.LENGTH_SHORT).show();
        } catch (Exception error) { Toast.makeText(this, error.getMessage(), Toast.LENGTH_LONG).show(); }
    }
    @Override protected void onDestroy() {
        handler.removeCallbacksAndMessages(null);
        nativeReady = false;
        super.onDestroy();
    }
}
