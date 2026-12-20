package org.finalfade.bpop;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Bundle;
import android.view.View;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.security.MessageDigest;
import java.util.Locale;

public final class SetupActivity extends Activity {
    static final String SHA256 = "1dfaff0e2a0f1308caecefaa3c87a45bca7029086b7f93de19d7323969a44e66";
    static final long ROM_SIZE = 33554432;
    private static final int IMPORT_ROM = 10;
    private TextView status;
    private Button importButton, playButton;
    private SharedPreferences prefs;

    static boolean ready(Activity a) {
        File rom = new File(a.getFilesDir(), "game.nds");
        return rom.isFile() && rom.length() == ROM_SIZE &&
            SHA256.equals(a.getSharedPreferences("game", MODE_PRIVATE).getString("rom_sha256", ""));
    }

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        prefs = getSharedPreferences("game", MODE_PRIVATE);
        if (ready(this) && !getIntent().getBooleanExtra("show_setup", false)) {
            play();
            return;
        }
        int pad = (int)(24 * getResources().getDisplayMetrics().density);
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(pad, pad, pad, pad);
        content.setBackgroundColor(0xff111820);
        TextView title = label("Battles of Prince of Persia", 26);
        content.addView(title);
        try {
            String version = getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
            content.addView(label("Android build " + version, 14));
        } catch (android.content.pm.PackageManager.NameNotFoundException ignored) {
            // The version line is optional. Import and launch are still available.
        }
        content.addView(label("Import your AB2P .nds file once. After that, opening the app goes straight into the game.", 17));
        status = label(ready(this) ? "Game ready." : "Choose the supplied 32 MB game file.", 16);
        content.addView(status);
        importButton = new Button(this);
        importButton.setText(ready(this) ? "Replace game file" : "Import game file");
        importButton.setOnClickListener(v -> {
            Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            pick.addCategory(Intent.CATEGORY_OPENABLE);
            pick.setType("*/*");
            startActivityForResult(pick, IMPORT_ROM);
        });
        content.addView(importButton);
        CheckBox big = new CheckBox(this);
        big.setText("Big-screen mode for the open phone");
        big.setTextColor(0xffeee5d5);
        big.setChecked(prefs.getBoolean("big_screen", true));
        big.setOnCheckedChangeListener((button, checked) -> prefs.edit().putBoolean("big_screen", checked).apply());
        content.addView(big);
        content.addView(label("Both DS screens keep their original shape. Controls move beside the lower screen when there is enough room. Tap MENU or use Back during play for display settings and quick saves.", 15));
        playButton = new Button(this);
        playButton.setText("Play");
        playButton.setEnabled(ready(this));
        playButton.setOnClickListener(v -> play());
        content.addView(playButton);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(content);
        setContentView(scroll);
    }

    private TextView label(String text, int size) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextSize(size);
        view.setTextColor(0xffeee5d5);
        view.setPadding(0, 12, 0, 18);
        return view;
    }
    private void play() {
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != IMPORT_ROM || result != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();
        status.setText("Importing and checking the game…");
        importButton.setEnabled(false);
        playButton.setEnabled(false);
        new Thread(() -> {
            File temporary = new File(getFilesDir(), "game.nds.import");
            try {
                MessageDigest digest = MessageDigest.getInstance("SHA-256");
                long total = 0;
                try (InputStream in = getContentResolver().openInputStream(uri);
                     FileOutputStream out = new FileOutputStream(temporary)) {
                    if (in == null) throw new Exception("Could not open the selected file.");
                    byte[] buffer = new byte[65536];
                    int count;
                    while ((count = in.read(buffer)) != -1) {
                        total += count;
                        if (total > ROM_SIZE) throw new Exception("Choose the supplied 32 MB AB2P .nds file.");
                        digest.update(buffer, 0, count);
                        out.write(buffer, 0, count);
                    }
                    out.getFD().sync();
                }
                StringBuilder hash = new StringBuilder();
                for (byte b : digest.digest()) hash.append(String.format(Locale.ROOT, "%02x", b & 255));
                if (total != ROM_SIZE || !SHA256.equals(hash.toString()))
                    throw new Exception("This build needs the supplied AB2P game file. The selected file does not match.");
                File target = new File(getFilesDir(), "game.nds");
                android.system.Os.rename(temporary.getAbsolutePath(), target.getAbsolutePath());
                if (!prefs.edit().putString("rom_sha256", SHA256).commit()) throw new Exception("Could not save the import setting.");
                runOnUiThread(() -> { if (!isFinishing()) play(); });
            } catch (Exception error) {
                temporary.delete();
                runOnUiThread(() -> {
                    status.setText(error.getMessage());
                    importButton.setEnabled(true);
                    playButton.setEnabled(ready(this));
                });
            }
        }, "Game import").start();
    }
}
