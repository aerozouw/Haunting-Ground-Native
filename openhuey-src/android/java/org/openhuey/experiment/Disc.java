package org.openhuey.experiment;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;

/** A disc image (ISO 9660, 2048-byte sectors): which game it is, by the executable in its root folder,
 * and the title's textures out of it. */
final class Disc {
    private static final int SECTOR = 2048;

    private Disc() {}

    static boolean isHauntingGround(File f) {
        try (RandomAccessFile in = new RandomAccessFile(f, "r")) {
            byte[] volume = new byte[SECTOR];
            in.seek(16L * SECTOR);
            in.readFully(volume);
            if (!new String(volume, 1, 5, StandardCharsets.US_ASCII).equals("CD001")) {
                return false;
            }
            /* all of it there: a copy still running, or cut short, is not */
            if (in.length() < u32(volume, 80) * SECTOR) {
                return false;
            }
            long at = u32(volume, 156 + 2) * SECTOR, size = u32(volume, 156 + 10);
            if (size <= 0 || size > 1 << 20) {
                return false;
            }
            byte[] root = new byte[(int) size];
            in.seek(at);
            in.readFully(root);
            String names = new String(root, StandardCharsets.ISO_8859_1);
            return names.contains("SLUS_210.75") || names.contains("SLES_528.77");
        } catch (IOException e) {
            return false;
        }
    }

    /** SYSTEM/TITLE.TEX: in DATA.CVM, a 0x1800-byte header and then an image of its own. Null: not there. */
    static byte[] titleTextures(File f) {
        try (RandomAccessFile in = new RandomAccessFile(f, "r")) {
            long[] cvm = entry(in, 0, root(in, 0), "DATA.CVM");
            if (cvm == null) {
                return null;
            }
            long base = cvm[0] + 0x1800;
            long[] folder = entry(in, base, root(in, base), "SYSTEM");
            long[] file = folder != null ? entry(in, base, folder, "TITLE.TEX") : null;
            if (file == null || file[1] <= 0 || file[1] > 8 << 20) {
                return null;
            }
            byte[] data = new byte[(int) file[1]];
            in.seek(file[0]);
            in.readFully(data);
            return data;
        } catch (IOException | IndexOutOfBoundsException e) {
            return null;
        }
    }

    /** The root folder of the image at `base`: where it is, its size. */
    private static long[] root(RandomAccessFile in, long base) throws IOException {
        byte[] volume = new byte[SECTOR];
        in.seek(base + 16L * SECTOR);
        in.readFully(volume);
        return new long[] {base + u32(volume, 156 + 2) * SECTOR, u32(volume, 156 + 10)};
    }

    /** What a folder has under a name (a file's ";1" left out): where it is, its size; or null. */
    private static long[] entry(RandomAccessFile in, long base, long[] folder, String name) throws IOException {
        if (folder[1] <= 0 || folder[1] > 1 << 20) {
            return null;
        }
        byte[] b = new byte[(int) folder[1]];
        in.seek(folder[0]);
        in.readFully(b);
        for (int i = 0; i + 33 < b.length; ) {
            int length = b[i] & 0xff;
            if (length == 0) {   /* (the rest of the sector is empty) */
                i = (i / SECTOR + 1) * SECTOR;
                continue;
            }
            String is = new String(b, i + 33, b[i + 32] & 0xff, StandardCharsets.ISO_8859_1);
            if ((is.indexOf(';') > 0 ? is.substring(0, is.indexOf(';')) : is).equalsIgnoreCase(name)) {
                return new long[] {base + u32(b, i + 2) * SECTOR, u32(b, i + 10)};
            }
            i += length;
        }
        return null;
    }

    private static long u32(byte[] b, int i) {
        return (b[i] & 0xffL) | (b[i + 1] & 0xffL) << 8 | (b[i + 2] & 0xffL) << 16 | (b[i + 3] & 0xffL) << 24;
    }
}
