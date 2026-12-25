package org.openhuey.experiment;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.storage.StorageManager;
import android.os.storage.StorageVolume;
import android.provider.Settings;
import android.view.View;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;

/** EXPERIMENTAL start page: the self test, the disc images found, and the log. */
public class MainActivity extends Activity {
    private LinearLayout list;
    private int rounds;   /* (a search for each showing: an older one's answer dropped) */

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

    private void askAllFiles() {
        startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                Uri.parse("package:" + getPackageName())));
    }

    /** One folder of the phone to choose from: its folders and .iso files; null: the storages (the
     * phone's own, a card or a USB drive). */
    private void browse(File dir) {
        List<File> in = new ArrayList<>();
        List<String> names = new ArrayList<>();
        if (dir == null) {
            for (StorageVolume v : getSystemService(StorageManager.class).getStorageVolumes()) {
                File at = Build.VERSION.SDK_INT >= 30 ? v.getDirectory()
                        : v.isPrimary() ? Environment.getExternalStorageDirectory() : null;
                if (at != null) {
                    in.add(at);
                    names.add("[Folder] " + v.getDescription(this));
                }
            }
        } else {
            File[] files = dir.listFiles();
            if (files == null) {
                files = new File[0];
            }
            Arrays.sort(files, (a, b) -> a.isDirectory() != b.isDirectory() ? (a.isDirectory() ? -1 : 1)
                    : a.getName().compareToIgnoreCase(b.getName()));
            in.add(isStorage(dir) ? null : dir.getParentFile());
            names.add("[Kembali ke folder atas]");
            for (File f : files) {
                if (f.isDirectory() && !f.getName().startsWith(".")) {
                    in.add(f);
                    names.add("[Folder] " + f.getName());
                } else if (isIso(f)) {
                    in.add(f);
                    names.add(f.getName() + String.format(Locale.ROOT, " (%.2f GB)", f.length() / 1e9));
                }
            }
        }
        new AlertDialog.Builder(this)
                .setTitle(dir == null ? "Penyimpanan" : dir.getPath())
                .setItems(names.toArray(new String[0]), (d, i) -> {
                    File f = in.get(i);
                    if (f == null || f.isDirectory()) {
                        browse(f);
                    } else if (Disc.isHauntingGround(f)) {
                        play(f.getAbsolutePath());
                    } else {
                        new AlertDialog.Builder(this)
                                .setMessage(f.getName() + " bukan ISO Haunting Ground (Amerika atau Eropa), "
                                        + "atau salinannya belum selesai.")
                                .setPositiveButton("Pilih yang lain", (e, j) -> browse(dir))
                                .show();
                    }
                })
                .setNegativeButton("Batal", null)
                .show();
    }

    private boolean isStorage(File dir) {
        for (StorageVolume v : getSystemService(StorageManager.class).getStorageVolumes()) {
            if (Build.VERSION.SDK_INT >= 30 && dir.equals(v.getDirectory())) {
                return true;
            }
        }
        return dir.equals(Environment.getExternalStorageDirectory()) || dir.getParentFile() == null;
    }

    private static boolean isIso(File f) {
        return f.getName().toLowerCase(Locale.ROOT).endsWith(".iso");
    }

    private void showFound(LinearLayout found, List<File> isos, List<File> others) {
        found.removeAllViews();
        for (File f : isos) {
            Button v = new Button(this);
            v.setText("Mainkan Haunting Ground: " + f.getName());
            v.setAllCaps(false);
            v.setOnClickListener(x -> play(f.getAbsolutePath()));
            found.addView(v);
            text(found, f.getParent(), 11);
        }
        if (isos.isEmpty()) {
            text(found, "ISO Haunting Ground belum ditemukan di HP ini.", 15);
        }
        for (File f : others) {
            text(found, "Dilewati, bukan Haunting Ground atau salinannya belum selesai: " + f.getName(), 12);
        }
    }

    private void text(String t, float size) {
        text(list, t, size);
    }

    private void text(LinearLayout to, String t, float size) {
        TextView v = new TextView(this);
        v.setText(t);
        v.setTextSize(size);
        v.setPadding(0, 12, 0, 12);
        v.setTextIsSelectable(true);
        to.addView(v);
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
        CheckBox smooth = new CheckBox(this);
        smooth.setText("60 fps (percobaan). Matikan kalau gambar aneh atau HP panas.");
        smooth.setChecked(smooth());
        smooth.setOnCheckedChangeListener((v, on) -> settings().edit().putBoolean("smooth", on).apply());
        list.addView(smooth);
        button("Mulai tes mesin", v -> play("--no-title", "--mod", "selftest/mod", "--eval", SELF_TEST, "selftest/data"));

        text("2. Main game: butuh ISO Haunting Ground (Amerika atau Eropa) dari disc milikmu. "
                + "Salin dulu file .iso dari laptop ke HP, misalnya ke folder Download.", 15);
        if (!allFiles()) {
            button("Izinkan membaca file di HP", v -> askAllFiles());
        }
        final LinearLayout found = new LinearLayout(this);
        found.setOrientation(LinearLayout.VERTICAL);
        list.addView(found);
        text(found, "Mencari file ISO...", 15);
        final int round = ++rounds;
        new Thread(() -> {   /* (the whole storage looked through: not on the screen's thread) */
            List<File> isos = new ArrayList<>(), others = new ArrayList<>();
            find(getExternalFilesDir(null), 1, isos, others);
            if (allFiles()) {
                find(Environment.getExternalStorageDirectory(), 6, isos, others);
            }
            runOnUiThread(() -> {
                if (round == rounds && !isDestroyed()) {
                    showFound(found, isos, others);
                }
            });
        }).start();
        button("Pilih file ISO sendiri", v -> {
            if (allFiles()) {
                browse(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS));
            } else {
                askAllFiles();
            }
        });
        button("Cari lagi", v -> show());

        text("3. Log terakhir", 15);
        button("Salin log", v -> {
            ((ClipboardManager) getSystemService(CLIPBOARD_SERVICE))
                    .setPrimaryClip(ClipData.newPlainText("openhuey.log", log(100000)));
            Toast.makeText(this, "Log disalin", Toast.LENGTH_SHORT).show();
        });
        text(log(3000), 11);
    }

    private SharedPreferences settings() {
        return getSharedPreferences("settings", MODE_PRIVATE);
    }

    private boolean smooth() {
        return settings().getBoolean("smooth", true);
    }

    private void play(String... args) {
        if (smooth()) {
            String[] more = Arrays.copyOf(args, args.length + 1);
            System.arraycopy(args, 0, more, 1, args.length);
            more[0] = "--smooth";
            args = more;
        }
        startActivity(new Intent(this, GameActivity.class).putExtra("args", args));
    }

    /** The .iso files in a folder and those in it: Haunting Ground's, and the others. */
    private static void find(File dir, int depth, List<File> isos, List<File> others) {
        File[] files = dir != null ? dir.listFiles() : null;
        if (files == null) {
            return;
        }
        for (File f : files) {
            if (f.isDirectory()) {
                if (depth > 1 && !f.getName().startsWith(".") && !f.getName().equals("Android")) {
                    find(f, depth - 1, isos, others);
                }
            } else if (isIso(f)) {
                (Disc.isHauntingGround(f) ? isos : others).add(f);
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
