package com.iceadventurequest.game;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Properties;

/** Check the external archive against the small manifest in the signed APK. */
final class GameExpansion {
    private GameExpansion() {}

    static void verify(File file, InputStream info) throws IOException {
        Properties expected = new Properties();
        expected.load(info);
        if (!file.isFile() || !file.getName().equals(expected.getProperty("name")) ||
                !Long.toString(file.length()).equals(expected.getProperty("size"))) {
            throw new IOException("Missing or mismatched expansion file");
        }
        MessageDigest hash;
        try {
            hash = MessageDigest.getInstance("SHA-256");
        } catch (NoSuchAlgorithmException e) {
            throw new IOException(e);
        }
        try (InputStream input = new FileInputStream(file)) {
            byte[] buffer = new byte[256 * 1024];
            int count;
            while ((count = input.read(buffer)) != -1) hash.update(buffer, 0, count);
        }
        StringBuilder actual = new StringBuilder(64);
        for (byte b : hash.digest()) {
            actual.append(Character.forDigit((b & 255) >>> 4, 16));
            actual.append(Character.forDigit(b & 15, 16));
        }
        if (!actual.toString().equals(expected.getProperty("sha256"))) {
            throw new IOException("Expansion checksum mismatch");
        }
    }
}
