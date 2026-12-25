package org.openhuey.experiment;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;

/** Which game a disc image is, by the executable in its root folder (ISO 9660, 2048-byte sectors). */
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

    private static long u32(byte[] b, int i) {
        return (b[i] & 0xffL) | (b[i + 1] & 0xffL) << 8 | (b[i + 2] & 0xffL) << 16 | (b[i + 3] & 0xffL) << 24;
    }
}
