package org.openhuey.experiment;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Shader;

/** The game's own title picture and logo, out of the player's disc image: the first texture of
 * SYSTEM/TITLE.TEX (512 x 512: the picture its top 336 lines, the logo the rest - the original's
 * SceneTitle_DrawPicture, SceneTitle_DrawLogo). Nothing of it is in the app. */
final class TitleArt {
    static final int W = 512, H = 512, PICTURE = 336;

    final Bitmap picture, logo;

    private TitleArt(int[] px) {
        picture = Bitmap.createBitmap(px, 0, W, W, PICTURE, Bitmap.Config.ARGB_8888);
        logo = Bitmap.createBitmap(px, PICTURE * W, W, W, H - PICTURE, Bitmap.Config.ARGB_8888);
    }

    static TitleArt from(byte[] bank) {
        int[] px = decode(bank);
        if (px == null) {
            return null;
        }
        for (int i = 0; i < PICTURE * W; i++) {   /* (the picture: nothing is behind it) */
            px[i] |= 0xff000000;
        }
        return new TitleArt(px);
    }

    /** The logo as an icon (an adaptive one's whole square, `size` across: its middle two thirds are
     * always seen) over the title's picture, darkened. Its two words one above the other where they
     * stand clear of each other: larger so. */
    Bitmap icon(int size) {
        Bitmap b = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(b);
        Paint p = new Paint(Paint.FILTER_BITMAP_FLAG | Paint.ANTI_ALIAS_FLAG);
        int w = logo.getWidth(), h = logo.getHeight();
        int[] px = new int[w * h];
        logo.getPixels(px, 0, w, 0, 0, w, h);
        int[][] parts = words(px, w, h);

        c.drawColor(0xff14080a);
        /* (the picture is 16:9 on the screen: as wide a part of it as it is high) */
        int across = W * 9 / 16;
        c.drawBitmap(picture, new Rect((W - across) / 2, 0, (W + across) / 2, PICTURE), new RectF(0, 0, size, size), p);
        p.setShader(new LinearGradient(0, 0, 0, size, 0x90100608, 0xd0100608, Shader.TileMode.CLAMP));
        c.drawRect(0, 0, size, size, p);
        p.setShader(null);

        float room = size * (parts.length > 1 ? 0.56f : 0.62f), tall = 0, gap = size * 0.02f;
        float[] high = new float[parts.length], wide = new float[parts.length];
        float stretch = 1280.0f / W / (377.0f / (H - PICTURE)), widest = 1;   /* (as the start page shows it) */
        for (int[] r : parts) {
            widest = Math.max(widest, (r[2] - r[0]) * stretch);
        }
        for (int i = 0; i < parts.length; i++) {
            wide[i] = (parts[i][2] - parts[i][0]) * stretch * room / widest;
            high[i] = (parts[i][3] - parts[i][1]) * room / widest;
            tall += high[i] + (i > 0 ? gap : 0);
        }
        float y = (size - tall) / 2;
        for (int i = 0; i < parts.length; i++) {
            int[] r = parts[i];
            c.drawBitmap(logo, new Rect(r[0], r[1], r[2], r[3]),
                    new RectF((size - wide[i]) / 2, y, (size + wide[i]) / 2, y + high[i]), p);
            y += high[i] + gap;
        }
        return b;
    }

    /** Where the logo's drawing is ({left, top, right, bottom}): one part, or two where an empty
     * strip near its middle parts them. */
    static int[][] words(int[] px, int w, int h) {
        int[] all = bounds(px, w, 0, 0, w, h);
        if (all == null) {
            return new int[][] {{0, 0, w, h}};
        }
        int wide = all[2] - all[0], from = -1, best = 0, at = 0;
        for (int x = all[0] + wide / 4; x <= all[2] - wide / 4; x++) {
            if (bounds(px, w, x, all[1], x + 1, all[3]) == null) {
                from = from < 0 ? x : from;
                if (x + 1 - from > best) {
                    best = x + 1 - from;
                    at = from;
                }
            } else {
                from = -1;
            }
        }
        if (best * 50 < wide || wide < (all[3] - all[1]) * 2) {   /* (too narrow a strip, or no line of words) */
            return new int[][] {all};
        }
        return new int[][] {bounds(px, w, all[0], all[1], at, all[3]), bounds(px, w, at + best, all[1], all[2], all[3])};
    }

    private static int[] bounds(int[] px, int w, int x0, int y0, int x1, int y1) {
        int[] r = {x1, y1, x0, y0};
        for (int y = y0; y < y1; y++) {
            for (int x = x0; x < x1; x++) {
                int c = px[y * w + x];
                /* (seen: neither see-through nor as good as black) */
                if ((c >>> 24) > 48 && Math.max(c >> 16 & 0xff, Math.max(c >> 8 & 0xff, c & 0xff)) > 24) {
                    r[0] = Math.min(r[0], x);
                    r[1] = Math.min(r[1], y);
                    r[2] = Math.max(r[2], x + 1);
                    r[3] = Math.max(r[3], y + 1);
                }
            }
        }
        return r[2] > r[0] ? r : null;
    }

    /** A .TEX bank's first texture as ARGB (as the program's data/tex.c); null if it isn't as expected. */
    static int[] decode(byte[] b) {
        final int t = 16;   /* its entry: format, palette's format, size, sizes in 16 bytes, where from the entry */
        if (b == null || b.length < 32 || u16(b, t + 4) != W || u16(b, t + 6) != H) {
            return null;
        }
        int psm = b[t] & 0xff, cpsm = b[t + 1] & 0xff, image = t + i32(b, t + 12), clut = image + u16(b, t + 8) * 16;
        int n = W * H, colours = psm == 0x13 ? 256 : psm == 0x14 ? 16 : 0;
        int[] px = new int[n];
        if (colours == 0) {   /* (32, 24 or 16 bits a pixel) */
            int size = psm == 0 ? 4 : psm == 1 ? 3 : psm == 2 ? 2 : 0;
            if (size == 0 || image < 0 || (long) image + (long) n * size > b.length) {
                return null;
            }
            for (int i = 0; i < n; i++) {
                px[i] = colour(b, image + i * size, size);
            }
            return px;
        }
        int size = cpsm == 2 ? 2 : 4;
        if (image < 0 || (long) image + n / (colours == 16 ? 2 : 1) > b.length || (long) clut + colours * size > b.length) {
            return null;
        }
        int[] palette = new int[colours];
        for (int i = 0; i < colours; i++) {
            int k = colours == 256 ? i & ~0x18 | (i & 0x08) << 1 | (i & 0x10) >> 1 : (i & 7) + (i >> 3) * 16;
            if (clut + (k + 1) * size > b.length) {
                k = i;
            }
            palette[i] = colour(b, clut + k * size, size);
        }
        for (int i = 0; i < n; i++) {
            px[i] = palette[colours == 256 ? b[image + i] & 0xff : (b[image + (i >> 1)] >> ((i & 1) * 4)) & 0xf];
        }
        return px;
    }

    private static int colour(byte[] b, int at, int size) {
        if (size == 2) {
            int c = u16(b, at);
            return ((c & 0x8000) != 0 ? 0xff000000 : 0) | (c & 0x1f) << 19 | (c >> 5 & 0x1f) << 11 | (c >> 10 & 0x1f) << 3;
        }
        int a = size == 4 ? Math.min(255, (b[at + 3] & 0xff) * 2) : 255;   /* (the GS: 0x80 is opaque) */
        return a << 24 | (b[at] & 0xff) << 16 | (b[at + 1] & 0xff) << 8 | b[at + 2] & 0xff;
    }

    private static int u16(byte[] b, int i) { return b[i] & 0xff | (b[i + 1] & 0xff) << 8; }

    private static int i32(byte[] b, int i) { return u16(b, i) | u16(b, i + 2) << 16; }
}
