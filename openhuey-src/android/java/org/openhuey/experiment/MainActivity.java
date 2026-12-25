package org.openhuey.experiment;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.content.res.ColorStateList;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.storage.StorageManager;
import android.os.storage.StorageVolume;
import android.provider.Settings;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;

/** EXPERIMENTAL start page: the game's own title picture and logo (TitleArt: from the player's disc
 * image, never in the app) with the start and the disc's choice low on the left. */
public class MainActivity extends Activity {
    private static final int GOLD = 0xffd9b878, IVORY = 0xfff1e8d8, INK = 0xff120d0c;

    private ImageView banner, logo;
    private TextView name, start, pick, note;
    private File iso;
    private int rounds;     /* (a search for each showing: an older one's answer dropped) */
    private String artOf;   /* the image whose picture is up */

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        FrameLayout page = new FrameLayout(this);
        page.setBackground(new GradientDrawable(GradientDrawable.Orientation.TL_BR, new int[] {0xff2b1a18, 0xff140d10, 0xff07070a}));

        banner = new ImageView(this);
        banner.setScaleType(ImageView.ScaleType.CENTER_CROP);
        page.addView(banner, fill());
        View shade = new View(this);   /* (dark on the left and below, for the words) */
        shade.setBackground(new GradientDrawable(GradientDrawable.Orientation.BL_TR, new int[] {0xd0080608, 0x38080608, 0x00080608}));
        page.addView(shade, fill());

        logo = new ImageView(this);
        logo.setScaleType(ImageView.ScaleType.FIT_CENTER);
        page.addView(logo, new FrameLayout.LayoutParams(dp(420), dp(124), Gravity.TOP | Gravity.CENTER_HORIZONTAL));
        ((FrameLayout.LayoutParams) logo.getLayoutParams()).topMargin = dp(56);
        name = words("HAUNTING GROUND", 38, IVORY);   /* (no disc image yet: its name in plain letters) */
        name.setTypeface(Typeface.create(Typeface.SERIF, Typeface.NORMAL));
        name.setLetterSpacing(0.18f);
        page.addView(name, new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.CENTER_HORIZONTAL));
        ((FrameLayout.LayoutParams) name.getLayoutParams()).topMargin = dp(92);

        LinearLayout low = new LinearLayout(this);
        low.setOrientation(LinearLayout.VERTICAL);
        LinearLayout row = new LinearLayout(this);
        row.setBaselineAligned(false);
        start = button("Mulai", true);
        pick = button("Pilih ISO", false);
        row.addView(start, new LinearLayout.LayoutParams(dp(176), dp(54)));
        row.addView(pick, new LinearLayout.LayoutParams(dp(136), dp(54)));
        ((LinearLayout.LayoutParams) pick.getLayoutParams()).leftMargin = dp(12);
        low.addView(row);
        note = words("", 13, 0xffcfc3b2);
        note.setMaxLines(2);
        note.setEllipsize(TextUtils.TruncateAt.MIDDLE);
        note.setPadding(dp(2), dp(10), 0, 0);
        low.addView(note, new LinearLayout.LayoutParams(dp(380), dp(48)));
        page.addView(low, corner(Gravity.BOTTOM | Gravity.LEFT, 44, 14));

        TextView more = words("Pengaturan", 15, 0xffd8cdbd);
        more.setPadding(dp(16), dp(14), dp(16), dp(14));
        more.setBackground(new RippleDrawable(ColorStateList.valueOf(0x40ffffff), null, rounded(Color.WHITE, 0)));
        more.setOnClickListener(v -> settingsPage());
        page.addView(more, corner(Gravity.BOTTOM | Gravity.RIGHT, 28, 22));

        pick.setOnClickListener(v -> {
            if (allFiles()) {
                browse(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS));
            } else {
                askAllFiles();
            }
        });
        setContentView(page);
    }

    @Override protected void onResume() {
        super.onResume();
        show();
    }

    @Override public void onWindowFocusChanged(boolean on) {
        super.onWindowFocusChanged(on);
        if (!on) {
            return;
        }
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController c = getWindow().getInsetsController();
            c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            c.hide(WindowInsets.Type.systemBars());
        } else {
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
        }
    }

    /* ---- pieces ---- */

    private int dp(float v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    private static FrameLayout.LayoutParams fill() {
        return new FrameLayout.LayoutParams(-1, -1);
    }

    private FrameLayout.LayoutParams corner(int gravity, int side, int below) {
        FrameLayout.LayoutParams at = new FrameLayout.LayoutParams(-2, -2, gravity);
        at.leftMargin = at.rightMargin = dp(side);
        at.bottomMargin = dp(below);
        return at;
    }

    private TextView words(String t, float size, int colour) {
        TextView v = new TextView(this);
        v.setText(t);
        v.setTextSize(size);
        v.setTextColor(colour);
        v.setShadowLayer(dp(3), 0, dp(1), 0xcc000000);
        return v;
    }

    private GradientDrawable rounded(int colour, int edge) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(colour);
        d.setCornerRadius(dp(4));
        if (edge != 0) {
            d.setStroke(dp(1), edge);
        }
        return d;
    }

    private TextView button(String t, boolean main) {
        TextView v = new TextView(this);
        v.setText(t);
        v.setTextSize(main ? 20 : 17);
        v.setTextColor(main ? INK : IVORY);
        v.setTypeface(Typeface.create(Typeface.SERIF, main ? Typeface.BOLD : Typeface.NORMAL));
        v.setGravity(Gravity.CENTER);
        v.setClickable(true);
        v.setFocusable(true);
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x50ffffff),
                main ? rounded(GOLD, 0) : rounded(0x80100c0c, 0xb0d9b878), null));
        return v;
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
                        settings().edit().putString("iso", f.getAbsolutePath()).apply();
                        show();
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

    private boolean allFiles() {
        return Build.VERSION.SDK_INT < 30 || Environment.isExternalStorageManager();
    }

    /** The page as things stand: the disc image chosen, else the first one found. */
    private void show() {
        final int round = ++rounds;
        final String chosen = settings().getString("iso", null);
        final boolean may = allFiles();
        ready(null, may ? "Mencari ISO Haunting Ground di HP..." : "Izinkan dulu aplikasi ini membaca file di HP.");
        if (!may) {
            start.setText("Izinkan");
            start.setAlpha(1.0f);
            start.setOnClickListener(v -> askAllFiles());
        }
        new Thread(() -> {   /* (the whole storage looked through: not on the screen's thread) */
            File iso = chosen != null && Disc.isHauntingGround(new File(chosen)) ? new File(chosen) : null;
            List<File> isos = new ArrayList<>(), others = new ArrayList<>();
            if (iso == null) {
                find(getExternalFilesDir(null), 1, isos, others);
                if (isos.isEmpty() && may) {
                    find(Environment.getExternalStorageDirectory(), 6, isos, others);
                }
                iso = isos.isEmpty() ? null : isos.get(0);
            }
            final File found = iso;
            final TitleArt art = found != null && !found.getPath().equals(artOf) ? TitleArt.from(Disc.titleTextures(found)) : null;
            runOnUiThread(() -> {
                if (round != rounds || isDestroyed()) {
                    return;
                }
                if (found != null) {
                    ready(found, found.getName());
                    settings().edit().putString("iso", found.getPath()).apply();
                } else if (may) {
                    ready(null, "ISO Haunting Ground belum ditemukan. Salin ke HP, lalu ketuk Pilih ISO.");
                }
                if (art != null) {
                    artOf = found.getPath();
                    /* (the PS2's 512 x 448 is a 4:3 screen: the picture 16:9 on it, the logo as much wider) */
                    banner.setImageBitmap(Bitmap.createScaledBitmap(art.picture, 1280, 720, true));
                    logo.setImageBitmap(Bitmap.createScaledBitmap(art.logo, 1280, 377, true));
                    name.setVisibility(View.GONE);
                    banner.setAlpha(0.0f);
                    logo.setAlpha(0.0f);
                    banner.animate().alpha(1.0f).setDuration(500);
                    logo.animate().alpha(1.0f).setDuration(900);
                }
            });
        }).start();
    }

    private void ready(File iso, String what) {
        this.iso = iso;
        start.setText("Mulai");
        start.setAlpha(iso != null ? 1.0f : 0.45f);
        start.setOnClickListener(iso != null ? v -> play(iso.getAbsolutePath()) : null);
        note.setText(what);
    }

    /** The rest: how smooth, the self test, the last log. */
    private void settingsPage() {
        LinearLayout list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setPadding(dp(24), dp(12), dp(24), dp(12));
        CheckBox smooth = new CheckBox(this);
        smooth.setText("60 fps (matikan kalau HP terlalu panas)");
        smooth.setTextSize(16);
        smooth.setChecked(smooth());
        smooth.setOnCheckedChangeListener((v, on) -> settings().edit().putBoolean("smooth", on).apply());
        list.addView(smooth);
        graphics(list);
        Button tour = new Button(this);
        tour.setText("Cek semua cutscene (beberapa menit)");
        tour.setEnabled(iso != null);
        tour.setOnClickListener(v -> play("--eval", "game:scene-tour", iso.getAbsolutePath()));
        list.addView(tour);
        TextView tourNote = new TextView(this);
        tourNote.setText("Semua shot cutscene digambar satu per satu tanpa suara. Yang ruangannya hilang dicatat di log. "
                + "Tunggu sampai tulisan SELESAI, tutup game, lalu buka lagi Pengaturan dan ketuk Salin log.");
        tourNote.setTextSize(13);
        list.addView(tourNote);
        TextView log = new TextView(this);
        log.setText(log(3000));
        log.setTextSize(11);
        log.setTextIsSelectable(true);
        log.setPadding(0, dp(12), 0, 0);
        list.addView(log);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(list);
        new AlertDialog.Builder(this)
                .setTitle("Pengaturan (OpenHuey Android, eksperimen)")
                .setView(scroll)
                .setPositiveButton("Tutup", null)
                .setNeutralButton("Tes mesin", (d, i) ->
                        play("--no-title", "--mod", "selftest/mod", "--eval", SELF_TEST, "selftest/data"))
                .setNegativeButton("Salin log", (d, i) -> {
                    ((ClipboardManager) getSystemService(CLIPBOARD_SERVICE))
                            .setPrimaryClip(ClipData.newPlainText("openhuey.log", log(100000)));
                    Toast.makeText(this, "Log disalin", Toast.LENGTH_SHORT).show();
                })
                .show();
    }

    /* ---- the picture: the game's own settings file (scripts/graphics.fs writes and reads the same) ---- */

    private static final float[] SCALES = {0.5f, 0.67f, 0.75f, 0.85f, 1.0f}, TEXTURES = {1, 2, 4, 8, 16}, SHARP = {0, 0.35f, 0.65f, 1.0f};
    private static final float SSAA = 1.5f;

    private void graphics(LinearLayout list) {
        final Graphics g = new Graphics(new File(getExternalFilesDir(null), "user/graphics.fs"));
        TextView head = new TextView(this);
        head.setText("Grafis");
        head.setTextSize(18);
        head.setTypeface(Typeface.create(Typeface.SERIF, Typeface.BOLD));
        head.setPadding(0, dp(12), 0, dp(2));
        list.addView(head);
        final Spinner[] size = new Spinner[1], edges = new Spinner[1];
        size[0] = choice(list, "Resolusi gambar", new String[] {"50%", "67%", "75%", "85%", "100%"}, nearest(SCALES, Math.min(1.0f, g.get("scale", 1.0f))), i -> {
            boolean ssaa = edges[0].getSelectedItemPosition() == 2;   /* (the picture larger than the screen: one or the other) */
            if (ssaa && i == SCALES.length - 1) {
                return;   /* (put there by SSAA's choice) */
            }
            g.set("scale", SCALES[i]);
            if (ssaa) {
                edges[0].setSelection(0);
            }
        });
        edges[0] = choice(list, "Penghalus tepi", new String[] {"Mati", "FXAA (ringan)", "SSAA 1,5x (berat)"},
                g.get("scale", 1.0f) > 1.0f ? 2 : g.get("fxaa", 0) != 0 ? 1 : 0, i -> {
            g.set("fxaa", i == 1);
            g.set("scale", i == 2 ? SSAA : SCALES[size[0].getSelectedItemPosition()]);
            if (i == 2) {
                size[0].setSelection(SCALES.length - 1);
            }
        });
        choice(list, "Anisotropic filtering", new String[] {"Mati", "2x", "4x", "8x", "16x"}, nearest(TEXTURES, g.get("anisotropy", 4)),
                i -> g.set("anisotropy", TEXTURES[i]));
        choice(list, "Penajaman", new String[] {"Mati", "Ringan", "Sedang", "Kuat"}, nearest(SHARP, g.get("sharpen", 0)), i -> g.set("sharpen", SHARP[i]));
        CheckBox textures = new CheckBox(this);
        textures.setText("Tekstur dan foto tajam");
        textures.setTextSize(16);
        textures.setChecked(g.get("sharp-textures", 1) != 0);
        textures.setOnCheckedChangeListener((v, on) -> g.set("sharp-textures", on));
        list.addView(textures);
        TextView about = new TextView(this);
        about.setText("Di bawah 100%, Penajaman sekaligus memperbesar gambar ke ukuran layar (Snapdragon GSR). "
                + "Kalau fps turun, coba 75% dengan Penajaman Sedang. Berlaku saat game dibuka lagi.");
        about.setTextSize(13);
        about.setPadding(0, 0, 0, dp(12));
        list.addView(about);
    }

    private static int nearest(float[] of, float x) {
        int best = 0;
        for (int i = 1; i < of.length; i++) {
            best = Math.abs(of[i] - x) < Math.abs(of[best] - x) ? i : best;
        }
        return best;
    }

    private interface Chosen { void at(int i); }

    private Spinner choice(LinearLayout list, String what, String[] names, int now, Chosen then) {
        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER_VERTICAL);
        TextView t = new TextView(this);
        t.setText(what);
        t.setTextSize(16);
        row.addView(t, new LinearLayout.LayoutParams(0, -2, 1));
        Spinner s = new Spinner(this);
        ArrayAdapter<String> a = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, names);
        a.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        s.setAdapter(a);
        s.setSelection(now, false);
        s.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            private int last = now;
            @Override public void onItemSelected(AdapterView<?> p, View v, int i, long id) {
                if (i != last) {   /* (told of the first one too: nothing chosen yet) */
                    last = i;
                    then.at(i);
                }
            }
            @Override public void onNothingSelected(AdapterView<?> p) { }
        });
        row.addView(s, new LinearLayout.LayoutParams(dp(200), dp(48)));
        list.addView(row);
        return s;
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
