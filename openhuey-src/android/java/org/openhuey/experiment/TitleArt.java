package org.openhuey.experiment;

import android.graphics.Bitmap;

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
