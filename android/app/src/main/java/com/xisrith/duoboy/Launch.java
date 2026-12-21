package com.xisrith.duoboy;

import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.provider.DocumentsContract;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.URLDecoder;

/**
 * Which game a launch intent names, the way the old app's LaunchIntentResolver read it: the intent's data (a
 * {@code content://} or {@code file://} link), or a string extra {@code rom}, {@code ROM}, {@code path}, {@code PATH},
 * {@code file} or {@code FILE} holding such a link or a bare path. Only GBA ROMs ({@code .gba}) count.
 */
final class Launch {
    private static final String[] EXTRAS = {"rom", "ROM", "path", "PATH", "file", "FILE"};
    private static final String FILE_SCHEME = "file://";
    private static final String CONTENT_SCHEME = "content://";

    /** The game as the intent names it (a link, or a path starting with a slash), or null when it names none. */
    static String target(Intent intent) {
        String data = intent == null ? null : intent.getDataString();
        if (data != null && isRom(name(data.trim()))) {
            return data.trim();
        }
        for (String key : EXTRAS) {
            String raw = intent == null ? null : intent.getStringExtra(key);
            if (raw == null || raw.trim().isEmpty()) {
                continue;
            }
            raw = raw.trim();
            if (raw.startsWith(CONTENT_SCHEME) || raw.startsWith(FILE_SCHEME)) {
                if (isRom(name(raw))) {
                    return raw;
                }
            } else if (isRom(raw)) {
                // A bare path: not URL-encoded, so '#', '?' and '%' are part of the name.
                return raw.startsWith("/") ? raw : "/" + raw;
            }
        }
        return null;
    }

    /**
     * The real file the core can map for {@link #target}'s answer (the core takes a path, not bytes). A path or a
     * {@code file://} link is that file. A {@code content://} link of Android's own storage provider (what the GammaOS
     * shell sends) is the file it stands for when the app may read it (All files access); any other content link is
     * copied into the cache under its own name, which is also the save's name. Not {@code /proc/self/fd/N}: the core
     * names the save after the ROM's file, and opens the path twice.
     */
    static File file(Context context, String target) throws IOException {
        if (!target.startsWith(CONTENT_SCHEME)) {
            File file = new File(target.startsWith(FILE_SCHEME) ? decode(strip(target).substring(FILE_SCHEME.length())) : target);
            if (!file.canRead()) {
                throw new IOException("Cannot read " + file);
            }
            return file;
        }
        Uri uri = Uri.parse(target);
        File direct = storageFile(uri);
        if (direct != null && direct.canRead()) {
            return direct;
        }
        File folder = new File(context.getCacheDir(), "rom");
        File[] old = folder.listFiles();
        if (old != null) {
            for (File file : old) {
                file.delete(); // one game's copy at a time
            }
        }
        folder.mkdirs();
        File copy = new File(folder, name(target));
        try (InputStream in = context.getContentResolver().openInputStream(uri); OutputStream out = new FileOutputStream(copy)) {
            if (in == null) {
                throw new IOException("Cannot open " + target);
            }
            byte[] buffer = new byte[1 << 16];
            for (int n; (n = in.read(buffer)) > 0; ) {
                out.write(buffer, 0, n);
            }
        } catch (SecurityException e) {
            throw new IOException("Not allowed to read " + target, e);
        }
        return copy;
    }

    /** The file behind a link of the externalstorage documents provider ({@code primary:ROMs/gba/a.gba}), or null. */
    private static File storageFile(Uri uri) {
        if (!"com.android.externalstorage.documents".equals(uri.getAuthority())) {
            return null;
        }
        try {
            String[] id = DocumentsContract.getDocumentId(uri).split(":", 2);
            if (id.length < 2 || id[1].contains("..")) {
                return null;
            }
            return new File("primary".equals(id[0]) ? "/storage/emulated/0" : "/storage/" + id[0], id[1]);
        } catch (IllegalArgumentException e) {
            return null;
        }
    }

    static boolean isRom(String name) {
        return name != null && name.toLowerCase(java.util.Locale.ROOT).endsWith(".gba");
    }

    /** The ROM's file name without its extension, used to name save-state slots. */
    static String baseName(File rom) {
        String name = rom.getName();
        int dot = name.lastIndexOf('.');
        return dot > 0 ? name.substring(0, dot) : name;
    }

    /** The manual save-state slot ({@code <ROM>.ss}). */
    static File stateFile(File statesDir, File rom) {
        return new File(statesDir, baseName(rom) + ".ss");
    }

    /** The automatic resume slot written on Quit and Home/background ({@code <ROM>.auto.ss}). */
    static File autoStateFile(File statesDir, File rom) {
        return new File(statesDir, baseName(rom) + ".auto.ss");
    }

    /**
     * Which save state a launch intent asks to load at startup, or null for a cold boot from {@code .sav}. Explicit
     * {@code --es state <path|name>} takes precedence; otherwise {@code --ez resume true} loads {@code <ROM>.auto.ss}
     * when it exists. Missing or unreadable files fall back to cold boot in the native loader.
     */
    static String initialState(Intent intent, File statesDir, File rom) {
        if (intent == null) {
            return null;
        }
        return resolveInitialState(intent.getStringExtra("state"), intent.getBooleanExtra("resume", false), statesDir, rom);
    }

    /** Resolves a state extra (absolute path or file name inside {@code statesDir}), or null when blank. */
    static String resolveStatePath(String stateExtra, File statesDir) {
        if (stateExtra == null || stateExtra.trim().isEmpty()) {
            return null;
        }
        String trimmed = stateExtra.trim();
        return trimmed.startsWith("/") ? trimmed : new File(statesDir, trimmed).getPath();
    }

    static String resolveInitialState(String stateExtra, boolean resumeExtra, File statesDir, File rom) {
        String explicit = resolveStatePath(stateExtra, statesDir);
        if (explicit != null) {
            return explicit;
        }
        if (resumeExtra) {
            File auto = autoStateFile(statesDir, rom);
            return auto.isFile() ? auto.getPath() : null;
        }
        return null;
    }

    /** A link's file name: the last piece of its decoded path, without query or fragment. */
    private static String name(String link) {
        String decoded = decode(strip(link));
        return decoded.substring(decoded.lastIndexOf('/') + 1);
    }

    private static String strip(String link) {
        int end = link.length();
        for (char mark : new char[] {'?', '#'}) {
            int at = link.indexOf(mark);
            if (at >= 0 && at < end) {
                end = at;
            }
        }
        return link.substring(0, end);
    }

    /** Percent-decoding only: URLDecoder alone would also turn a literal '+' into a space. */
    private static String decode(String text) {
        try {
            return URLDecoder.decode(text.replace("+", "%2B"), "UTF-8");
        } catch (Exception e) {
            return text;
        }
    }

    private Launch() {
    }
}
