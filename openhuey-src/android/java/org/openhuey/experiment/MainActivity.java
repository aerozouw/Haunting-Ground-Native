package org.openhuey.experiment;

import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/** EXPERIMENTAL start page: the self test, the disc images found, and the log. */
public class MainActivity extends Activity {
    private LinearLayout list;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        int p = (int) (20 * getResources().getDisplayMetrics().density);
        list.setPadding(p, p, p, p);
        ScrollView s = new ScrollView(this);
        s.setFitsSystemWindows(true);
        s.addView(list);
        setContentView(s);
    }

    @Override protected void onResume() {
        super.onResume();
        show();
    }

    private void text(String t, float size) {
        TextView v = new TextView(this);
        v.setText(t);
        v.setTextSize(size);
        v.setPadding(0, 12, 0, 12);
        v.setTextIsSelectable(true);
        list.addView(v);
    }

    private void button(String t, View.OnClickListener l) {
        Button v = new Button(this);
        v.setText(t);
        v.setAllCaps(false);
        v.setOnClickListener(l);
        list.addView(v);
    }

    private boolean allFiles() {
        return Build.VERSION.SDK_INT < 30 || Environment.isExternalStorageManager();
    }

    private void show() {
        list.removeAllViews();
        text("OpenHuey Android (eksperimen)", 22);
        text("1. Tes mesin: tidak butuh ISO. Harus terlihat kubus emas berputar, angka fps, dan tombol sentuh yang menyala saat ditekan.", 15);
        button("Mulai tes mesin", v -> play("--no-title", "--mod", "selftest/mod", "--eval", SELF_TEST, "selftest/data"));

        text("2. Main game: butuh ISO Haunting Ground (Amerika atau Eropa) dari disc milikmu, "
                + "di folder Download atau di folder aplikasi ini.", 15);
        List<File> isos = new ArrayList<>();
        find(getExternalFilesDir(null), isos);
        if (allFiles()) {
            find(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS), isos);
        } else {
            button("Izinkan membaca folder Download", v -> startActivity(new Intent(
                    Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, Uri.parse("package:" + getPackageName()))));
        }
        if (isos.isEmpty()) {
            text("Belum ada file .iso yang ditemukan.", 15);
        }
        for (File f : isos) {
            button("Mainkan: " + f.getName(), v -> play(f.getAbsolutePath()));
        }

        text("3. Log terakhir", 15);
        button("Salin log", v -> {
            ((ClipboardManager) getSystemService(CLIPBOARD_SERVICE))
                    .setPrimaryClip(ClipData.newPlainText("openhuey.log", log(100000)));
            Toast.makeText(this, "Log disalin", Toast.LENGTH_SHORT).show();
        });
        text(log(3000), 11);
    }

    private void play(String... args) {
        startActivity(new Intent(this, GameActivity.class).putExtra("args", args));
    }

    private static void find(File dir, List<File> out) {
        File[] files = dir != null ? dir.listFiles() : null;
        if (files == null) {
            return;
        }
        for (File f : files) {
            if (f.isFile() && f.getName().toLowerCase(Locale.ROOT).endsWith(".iso")) {
                out.add(f);
            }
        }
    }

    private String log(int most) {
        try (RandomAccessFile f = new RandomAccessFile(new File(getExternalFilesDir(null), "openhuey.log"), "r")) {
            byte[] b = new byte[(int) Math.min(most, f.length())];
            f.seek(f.length() - b.length);
            f.readFully(b);
            return new String(b, StandardCharsets.UTF_8);
        } catch (Exception e) {
            return "(belum ada log)";
        }
    }

    /** Two cubes drawn by the game's own renderer, and how many game ticks a second it keeps. */
    private static final String SELF_TEST =
            "USING: engine graphics vectors ; "
            + "variable pp  s\" PROPS/item.gltf\" prop-load pp ! "
            + "variable qq  s\" PROPS/item.gltf\" prop-load qq ! "
            + "variable nn "
            + "pp @ -1 0e 0e 0e prop-place  pp @ 40e prop-scale "
            + "qq @ -1 0e -130e 0e prop-place  qq @ 0e 0.5e 0e prop-turn  qq @ 90e prop-scale "
            + "0.1e 0.15e 0.3e clear-color  look-low-power "
            + ": self-test  1 nn +!  0e 60e 260e cam-at  pp @ 0.3e nn @ s>f 0.03e f* 0.1e prop-turn ; "
            + "' self-test on-tick";
}
