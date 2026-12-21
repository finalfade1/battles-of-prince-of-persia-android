package org.finalfade.bpop;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

final class SaveTransfer {
    private static final byte[] MAGIC = {'N','D','S','S','T','A','T','E'};
    static final int LIMIT = 32 * 1024 * 1024;

    // Only stage bounded documents. The runtime checks identity and contents.
    static void copy(InputStream in, OutputStream out, boolean state) throws IOException {
        if (in == null || out == null) throw new IOException("Could not open the document.");
        byte[] buf = new byte[65536];
        int total = 0;
        int limit = state ? LIMIT : 8192;
        for (int n; (n = in.read(buf)) != -1; total += n) {
            if (n == 0 || n > limit - total) throw new IOException("Invalid backup size.");
            if (state) {
                for (int i=0; i<n && total+i<MAGIC.length; i++)
                    if (buf[i] != MAGIC[total+i]) throw new IOException("Choose a .nss quick save.");
            }
            out.write(buf, 0, n);
        }
        if (state ? total <= MAGIC.length : total != limit)
            throw new IOException("Incomplete backup file.");
    }
}
