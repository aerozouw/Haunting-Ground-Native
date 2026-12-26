package org.openhuey.experiment;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.AlertDialog;
import android.app.Dialog;
import android.content.ActivityNotFoundException;
import android.content.ContentValues;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ShortcutInfo;
import android.content.pm.ShortcutManager;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.Icon;
import android.graphics.drawable.RippleDrawable;
import android.content.res.ColorStateList;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.storage.StorageManager;
import android.os.storage.StorageVolume;
import android.provider.MediaStore;
import android.provider.Settings;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Date;
import java.util.List;
import java.util.Locale;

/** EXPERIMENTAL start page: the game's own title picture and logo (TitleArt: from the player's disc
 * image, never in the app) with the start and the disc's choice low on the left. */
public class MainActivity extends Activity {
    private static final int GOLD = 0xffd9b878, IVORY = 0xfff1e8d8, INK = 0xff120d0c;
    private static final String HOME = "github.com/aerozouw/Haunting-Ground-Native";   /* the only place the app is given out */

    private ImageView banner, logo;
    private TextView name, start, pick, note;
    private File iso;
    private int rounds;     /* (a search for each showing: an older one's answer dropped) */
    private String artOf;   /* the image whose picture is up */
    private View warning;   /* (over the page as the app opens; null once gone) */
    private Bitmap icon;    /* the title's logo as an icon, once that image is read */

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
        start = button("Start", true);
        pick = button("Choose ISO", false);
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

        TextView more = words("Settings", 15, 0xffd8cdbd);
        more.setPadding(dp(16), dp(14), dp(16), dp(14));
        more.setBackground(new RippleDrawable(ColorStateList.valueOf(0x40ffffff), null, rounded(Color.WHITE, 0)));
        more.setOnClickListener(v -> settingsPage());
        page.addView(more, corner(Gravity.BOTTOM | Gravity.RIGHT, 28, 22));

        ImageView github = new ImageView(this);
        github.setImageResource(getResources().getIdentifier("github", "drawable", getPackageName()));
        github.setPadding(dp(11), dp(11), dp(11), dp(11));
        github.setContentDescription("This app on GitHub");
        github.setBackground(new RippleDrawable(ColorStateList.valueOf(0x40ffffff), oval(0x66100c0c), oval(Color.WHITE)));
        github.setOnClickListener(v -> openHome());
        FrameLayout.LayoutParams at = new FrameLayout.LayoutParams(dp(52), dp(52), Gravity.TOP | Gravity.RIGHT);
        at.rightMargin = dp(36);
        at.topMargin = dp(20);
        page.addView(github, at);

        pick.setOnClickListener(v -> {
            if (allFiles()) {
                browse(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS));
            } else {
                askAllFiles();
            }
        });
        if (b == null) {   /* (opened, not made anew by the phone) */
            page.addView(warning = warning(), fill());
        }
        setContentView(page);
    }

    /** Where the app may be had, said before the page: faded in, read, faded out; a tap ends it. */
    private View warning() {
        LinearLayout over = new LinearLayout(this);
        over.setOrientation(LinearLayout.VERTICAL);
        over.setGravity(Gravity.CENTER);
        over.setBackgroundColor(Color.BLACK);
        over.setPadding(dp(48), dp(16), dp(48), dp(16));
        TextView head = words("Download only from my GitHub", 24, GOLD);
        head.setTypeface(Typeface.create(Typeface.SERIF, Typeface.NORMAL));
        TextView why = words("Do not download this app from piracy websites. Their copies may have viruses hidden inside.", 17, IVORY);
        TextView where = words(HOME, 15, 0xffcfc3b2);
        LinearLayout said = new LinearLayout(this);
        said.setOrientation(LinearLayout.VERTICAL);
        for (TextView v : new TextView[] {head, why, where}) {
            v.setGravity(Gravity.CENTER);
            said.addView(v, new LinearLayout.LayoutParams(-1, -2));
            ((LinearLayout.LayoutParams) v.getLayoutParams()).bottomMargin = dp(14);
        }
        over.addView(said, new LinearLayout.LayoutParams(-1, -2));
        said.setAlpha(0.0f);
        said.animate().alpha(1.0f).setStartDelay(200).setDuration(800);
        over.setOnClickListener(v -> endWarning());
        over.postDelayed(this::endWarning, 6000);
        return over;
    }

    private void endWarning() {
        final View over = warning;
        if (over == null) {
            return;
        }
        warning = null;
        over.setClickable(false);
        over.animate().alpha(0.0f).setDuration(800).withEndAction(() -> {
            ((FrameLayout) over.getParent()).removeView(over);
            offerIcon();
        });
    }

    private void openHome() {
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse("https://" + HOME)));
        } catch (ActivityNotFoundException e) {
            told("No browser found. The address: " + HOME);
        }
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
        fullScreen(getWindow());
    }

    private static void fullScreen(Window w) {
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController c = w.getInsetsController();
            if (c != null) {
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                c.hide(WindowInsets.Type.systemBars());
            }
        } else {
            w.addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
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

    private static GradientDrawable oval(int colour) {
        GradientDrawable d = new GradientDrawable();
        d.setShape(GradientDrawable.OVAL);
        d.setColor(colour);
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
            names.add("[Up one folder]");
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
                .setTitle(dir == null ? "Storage" : dir.getPath())
                .setItems(names.toArray(new String[0]), (d, i) -> {
                    File f = in.get(i);
                    if (f == null || f.isDirectory()) {
                        browse(f);
                    } else if (Disc.isHauntingGround(f)) {
                        settings().edit().putString("iso", f.getAbsolutePath()).apply();
                        show();
                    } else {
                        new AlertDialog.Builder(this)
                                .setMessage(f.getName() + " isn't a Haunting Ground ISO (US or European), "
                                        + "or its copy isn't finished.")
                                .setPositiveButton("Choose another", (e, j) -> browse(dir))
                                .show();
                    }
                })
                .setNegativeButton("Cancel", null)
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
        ready(null, may ? "Looking for the Haunting Ground ISO..." : "Allow this app to read the files on your phone first.");
        if (!may) {
            start.setText("Allow");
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
            final Bitmap logoIcon = art != null ? art.icon(432) : null;
            runOnUiThread(() -> {
                if (round != rounds || isDestroyed()) {
                    return;
                }
                if (found != null) {
                    ready(found, found.getName());
                    settings().edit().putString("iso", found.getPath()).apply();
                } else if (may) {
                    ready(null, "No Haunting Ground ISO found. Copy it to your phone, then tap Choose ISO.");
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
                    icon = logoIcon;
                    setTaskDescription(new ActivityManager.TaskDescription("Haunting Ground", icon));
                    offerIcon();
                }
            });
        }).start();
    }

    private void ready(File iso, String what) {
        this.iso = iso;
        start.setText("Start");
        start.setAlpha(iso != null ? 1.0f : 0.45f);
        start.setOnClickListener(iso != null ? v -> play(iso.getAbsolutePath()) : null);
        note.setText(what);
    }

    /* ---- the title's logo as the icon on the home screen: an app's own icon is fixed in its APK, and
     * the logo is the game's, so it goes there as a shortcut made from the player's disc image ---- */

    private static final String PIN = "title-logo";

    private boolean pinned() {
        for (ShortcutInfo s : getSystemService(ShortcutManager.class).getPinnedShortcuts()) {
            if (s.getId().equals(PIN) && s.isEnabled()) {
                return true;
            }
        }
        return false;
    }

    /** Once, with the page in view and the logo read: later from the settings. */
    private void offerIcon() {
        if (icon != null && warning == null && !isDestroyed() && !settings().getBoolean("icon-asked", false) && !pinned()) {
            settings().edit().putBoolean("icon-asked", true).apply();
            pinIcon();
        }
    }

    /** The phone asked to put it there (it asks the player); false if it can't. */
    private boolean pinIcon() {
        ShortcutManager m = getSystemService(ShortcutManager.class);
        try {
            return icon != null && m.isRequestPinShortcutSupported() && m.requestPinShortcut(
                    new ShortcutInfo.Builder(this, PIN).setShortLabel("Haunting Ground").setIcon(Icon.createWithAdaptiveBitmap(icon))
                            .setIntent(new Intent(Intent.ACTION_MAIN).setClass(this, MainActivity.class)).build(), null);
        } catch (RuntimeException e) {
            android.util.Log.w("openhuey", "icon not added", e);
            return false;
        }
    }

    /** From the settings: some phones (Xiaomi's) drop the request unsaid until the app is allowed it. */
    private void addIcon(View from) {
        if (icon == null) {
            told("Choose the Haunting Ground ISO first.");
            return;
        }
        boolean asked = pinIcon();
        from.postDelayed(() -> {
            if (isDestroyed() || (asked && !from.hasWindowFocus())) {   /* (the phone's own question is up) */
                return;
            }
            if (pinned()) {
                told("The icon is on your home screen.");
                return;
            }
            new AlertDialog.Builder(this)
                    .setMessage("Your phone didn't ask to add the icon. Allow \"Home screen shortcuts\" in this app's permissions, then tap Add again.")
                    .setPositiveButton("Open app settings", (d, i) -> startActivity(new Intent(
                            Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:" + getPackageName()))))
                    .setNegativeButton("Close", null)
                    .show();
        }, 1500);
    }

    /* ---- the settings: a page of its own over the start, a row for each, its choices in a line ---- */

    private static final float[] SCALES = {0.5f, 0.67f, 0.75f, 0.85f, 1.0f}, TEXTURES = {1, 2, 4, 8, 16}, SHARP = {0, 0.35f, 0.65f, 1.0f},
            BEHIND = {12, 17, 24}, LOOK = {0.6f, 1.0f, 1.6f};
    private static final float SSAA = 1.5f;

    private void settingsPage() {
        final Dialog d = new Dialog(this, android.R.style.Theme_DeviceDefault_NoActionBar_Fullscreen);
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setBackground(new GradientDrawable(GradientDrawable.Orientation.TL_BR, new int[] {0xff2b1a18, 0xff140d10, 0xff07070a}));

        LinearLayout top = new LinearLayout(this);
        top.setGravity(Gravity.CENTER_VERTICAL);
        top.setPadding(dp(44), dp(14), dp(44), dp(6));
        TextView title = words("Settings", 26, IVORY);
        title.setTypeface(Typeface.create(Typeface.SERIF, Typeface.NORMAL));
        top.addView(title, new LinearLayout.LayoutParams(0, -2, 1));
        TextView done = button("Done", true);
        done.setTextSize(17);
        done.setOnClickListener(v -> d.dismiss());
        top.addView(done, new LinearLayout.LayoutParams(dp(112), dp(44)));
        page.addView(top);

        LinearLayout list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setPadding(dp(44), 0, dp(44), dp(20));
        graphics(list);
        section(list, "App");
        LinearLayout home = row(list, "Home screen icon", "The title logo, read from your ISO");
        TextView add = button("Add", false);
        add.setTextSize(15);
        add.setOnClickListener(v -> addIcon(v));
        home.addView(add, new LinearLayout.LayoutParams(dp(176), dp(44)));
        section(list, "Log");
        LinearLayout row = row(list, "Latest log", "What the game wrote the last time it ran");
        TextView save = button("Save to Download", false);
        save.setTextSize(15);
        save.setOnClickListener(v -> saveLog());
        row.addView(save, new LinearLayout.LayoutParams(dp(176), dp(44)));
        ScrollView scroll = new ScrollView(this);
        scroll.addView(list);
        page.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        d.setContentView(page);
        d.show();
        fullScreen(d.getWindow());
    }

    /** The view and the picture: the game's own settings file (scripts/graphics.fs writes and reads the same). */
    private void graphics(LinearLayout list) {
        final Graphics g = new Graphics(new File(getExternalFilesDir(null), "user/graphics.fs"));
        section(list, "Camera");
        choice(list, "View", "Also switched in the game, by the camera button at the top left", new String[] {"Original", "Third person"},
                g.get("third-person", 0) != 0 ? 1 : 0, i -> g.set("third-person", i == 1));
        choice(list, "Third person distance", "How far behind Fiona", new String[] {"Close", "Medium", "Far"},
                nearest(BEHIND, g.get("third-distance", BEHIND[1])), i -> g.set("third-distance", BEHIND[i]));
        choice(list, "Look speed", "Drag on the right side of the screen to look around", new String[] {"Slow", "Normal", "Fast"},
                nearest(LOOK, g.get("look-speed", LOOK[1])), i -> g.set("look-speed", LOOK[i]));
        section(list, "Graphics");
        choice(list, "Frame rate", "30 fps keeps the phone cooler", new String[] {"30 fps", "60 fps"}, smooth() ? 1 : 0,
                i -> settings().edit().putBoolean("smooth", i == 1).apply());
        /* (SSAA draws the picture larger than the screen: one or the other) */
        final Choice[] size = new Choice[1], edges = new Choice[1];
        size[0] = choice(list, "Resolution", "Lower is faster", new String[] {"50%", "67%", "75%", "85%", "100%"},
                nearest(SCALES, Math.min(1.0f, g.get("scale", 1.0f))), i -> {
            g.set("scale", SCALES[i]);
            if (edges[0].now == 2) {
                edges[0].show(0);
            }
        });
        edges[0] = choice(list, "Anti-aliasing", "SSAA is heavy", new String[] {"Off", "FXAA", "SSAA 1.5x"},
                g.get("scale", 1.0f) > 1.0f ? 2 : g.get("fxaa", 0) != 0 ? 1 : 0, i -> {
            g.set("fxaa", i == 1);
            g.set("scale", i == 2 ? SSAA : SCALES[size[0].now]);
            if (i == 2) {
                size[0].show(SCALES.length - 1);
            }
        });
        choice(list, "Anisotropic filtering", "Clearer floors and walls at an angle", new String[] {"Off", "2x", "4x", "8x", "16x"},
                nearest(TEXTURES, g.get("anisotropy", 4)), i -> g.set("anisotropy", TEXTURES[i]));
        choice(list, "Sharpening", "Also upscales when the resolution is under 100%", new String[] {"Off", "Low", "Medium", "High"},
                nearest(SHARP, g.get("sharpen", 0)), i -> g.set("sharpen", SHARP[i]));
        choice(list, "Sharp textures", "Crisper textures and photos", new String[] {"Off", "On"},
                g.get("sharp-textures", 1) != 0 ? 1 : 0, i -> g.set("sharp-textures", i == 1));
    }

    private void section(LinearLayout list, String what) {
        TextView t = words(what, 14, GOLD);
        t.setLetterSpacing(0.06f);
        t.setPadding(0, dp(16), 0, dp(4));
        list.addView(t);
        View line = new View(this);
        line.setBackgroundColor(0x40d9b878);
        list.addView(line, new LinearLayout.LayoutParams(-1, dp(1)));
    }

    private LinearLayout row(LinearLayout list, String what, String about) {
        LinearLayout row = new LinearLayout(this), said = new LinearLayout(this);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(0, dp(6), 0, dp(6));
        said.setOrientation(LinearLayout.VERTICAL);
        said.addView(words(what, 17, IVORY));
        said.addView(words(about, 13, 0xffb3a797));
        row.addView(said, new LinearLayout.LayoutParams(0, -2, 1));
        list.addView(row);
        return row;
    }

    private interface Chosen { void at(int i); }

    /** A row's choices in a line, the one in use lit. */
    private final class Choice {
        private final TextView[] all;
        int now;

        Choice(LinearLayout row, String[] names, int first, Chosen then) {
            all = new TextView[names.length];
            for (int i = 0; i < names.length; i++) {
                final int at = i;
                all[i] = new TextView(MainActivity.this);
                all[i].setText(names[i]);
                all[i].setTextSize(15);
                all[i].setGravity(Gravity.CENTER);
                all[i].setMinWidth(dp(60));
                all[i].setPadding(dp(12), 0, dp(12), 0);
                all[i].setOnClickListener(v -> {
                    if (at != now) {
                        show(at);
                        then.at(at);
                    }
                });
                row.addView(all[i], new LinearLayout.LayoutParams(-2, dp(44)));
                ((LinearLayout.LayoutParams) all[i].getLayoutParams()).leftMargin = dp(6);
            }
            show(first);
        }

        void show(int which) {
            now = which;
            for (int i = 0; i < all.length; i++) {
                all[i].setSelected(i == which);
                all[i].setTextColor(i == which ? INK : IVORY);
                all[i].setBackground(new RippleDrawable(ColorStateList.valueOf(0x50ffffff),
                        i == which ? rounded(GOLD, 0) : rounded(0x60100c0c, 0x60d9b878), null));
            }
        }
    }

    private Choice choice(LinearLayout list, String what, String about, String[] names, int now, Chosen then) {
        return new Choice(row(list, what, about), names, now, then);
    }

    /* ---- the log of the last run, copied into the phone's Download folder ---- */

    private void saveLog() {
        final File from = new File(getExternalFilesDir(null), "openhuey.log");
        if (from.length() == 0) {
            told("No log yet. Play the game once first.");
            return;
        }
        final String name = "haunting-ground-log-" + new SimpleDateFormat("yyyyMMdd-HHmmss", Locale.ROOT).format(new Date()) + ".txt";
        new Thread(() -> {
            String said;
            try {
                if (Build.VERSION.SDK_INT >= 29) {
                    ContentValues v = new ContentValues();
                    v.put(MediaStore.MediaColumns.DISPLAY_NAME, name);
                    v.put(MediaStore.MediaColumns.MIME_TYPE, "text/plain");
                    v.put(MediaStore.MediaColumns.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS);
                    v.put(MediaStore.MediaColumns.IS_PENDING, 1);
                    Uri at = getContentResolver().insert(MediaStore.Downloads.getContentUri(MediaStore.VOLUME_EXTERNAL_PRIMARY), v);
                    if (at == null) {
                        throw new IOException("no place given for it");
                    }
                    try {
                        try (OutputStream out = getContentResolver().openOutputStream(at)) {
                            copy(from, out);
                        }
                        v.clear();
                        v.put(MediaStore.MediaColumns.IS_PENDING, 0);
                        getContentResolver().update(at, v, null, null);
                    } catch (IOException | RuntimeException e) {
                        getContentResolver().delete(at, null, null);   /* (the empty one just made) */
                        throw e;
                    }
                } else {
                    try (OutputStream out = new FileOutputStream(new File(
                            Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS), name))) {
                        copy(from, out);
                    }
                }
                said = "Saved to Download/" + name;
            } catch (IOException | RuntimeException e) {
                android.util.Log.w("openhuey", "log not saved", e);
                said = "Couldn't save the log: " + e.getMessage();
            }
            final String what = said;
            runOnUiThread(() -> told(what));
        }).start();
    }

    private static void copy(File from, OutputStream to) throws IOException {
        if (to == null) {
            throw new IOException("it can't be written");
        }
        try (FileInputStream in = new FileInputStream(from)) {
            byte[] b = new byte[1 << 16];
            for (int n; (n = in.read(b)) > 0; ) {
                to.write(b, 0, n);
            }
        }
    }

    private void told(String what) {
        Toast.makeText(getApplicationContext(), what, Toast.LENGTH_LONG).show();
    }

    private static int nearest(float[] of, float x) {
        int best = 0;
        for (int i = 1; i < of.length; i++) {
            best = Math.abs(of[i] - x) < Math.abs(of[best] - x) ? i : best;
        }
        return best;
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
}
