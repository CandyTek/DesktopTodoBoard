package com.candytek.todoboard;

import android.content.Context;
import android.util.AtomicFile;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;

final class Files {
    private static AtomicFile file(Context context, String name) {
        return new AtomicFile(new File(context.getFilesDir(), name));
    }

    static boolean exists(Context context, String name) {
        File base = file(context, name).getBaseFile();
        return base.exists() || new File(base.getPath() + ".bak").exists();
    }

    static String read(Context context, String name) throws IOException {
        if (!exists(context, name)) return null;
        try (InputStream in = file(context, name).openRead()) {
            return decode(bytes(in, Board.MAX_BLOCK * 2));
        }
    }

    static String decode(byte[] data) throws IOException {
        return StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(data)).toString();
    }

    static byte[] bytes(InputStream input, int max) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[16384];
        int n;
        while ((n = input.read(buffer)) != -1) {
            if (out.size() + n > max) throw new IOException("File too large");
            out.write(buffer, 0, n);
        }
        return out.toByteArray();
    }

    static void write(Context context, String name, String data) throws IOException {
        byte[] bytes = data.getBytes(StandardCharsets.UTF_8);
        if (bytes.length > Board.MAX_BLOCK * 2) throw new IOException("File too large");
        AtomicFile file = file(context, name);
        FileOutputStream out = file.startWrite();
        try {
            out.write(bytes);
            file.finishWrite(out);
        } catch (IOException | RuntimeException error) {
            file.failWrite(out);
            throw error;
        }
    }

    static void delete(Context context, String name) { file(context, name).delete(); }
}
