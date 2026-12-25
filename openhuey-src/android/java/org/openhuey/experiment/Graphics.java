package org.openhuey.experiment;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/** The game's saved picture settings, `<value> gfx gfx.<name> sf!` a line (scripts/graphics.fs:
 * read over the look a fresh start has, so a file with a few of them is enough). */
final class Graphics {
    private static final String HEAD = "USING: engine ;";
    private final File file;
    private final List<String> lines = new ArrayList<>();

    Graphics(File file) {
        this.file = file;
        try {
            lines.addAll(Files.readAllLines(file.toPath(), StandardCharsets.UTF_8));
        } catch (IOException e) {
            /* (none yet) */
        }
        if (!lines.contains(HEAD)) {
            lines.add(0, HEAD);
        }
    }

    private int find(String name) {
        for (int i = 0; i < lines.size(); i++) {
            if (lines.get(i).contains(" gfx gfx." + name + " ")) {
                return i;
            }
        }
        return -1;
    }

    float get(String name, float none) {
        int i = find(name);
        try {
            return i < 0 ? none : Float.parseFloat(lines.get(i).trim().split(" ")[0]);
        } catch (NumberFormatException e) {
            return none;
        }
    }

    void set(String name, float x) { put(name, String.format(Locale.ROOT, "%.6f", x), "sf!"); }
    void set(String name, boolean on) { put(name, on ? "1" : "0", "l!"); }

    private void put(String name, String value, String store) {
        String line = value + " gfx gfx." + name + " " + store;
        int i = find(name);
        if (i < 0) {
            lines.add(line);
        } else {
            lines.set(i, line);
        }
        try {
            File dir = file.getParentFile();
            if (dir != null) {
                dir.mkdirs();
            }
            Files.write(file.toPath(), lines, StandardCharsets.UTF_8);
        } catch (IOException e) {
            android.util.Log.w("openhuey", "graphics.fs not written", e);
        }
    }
}
