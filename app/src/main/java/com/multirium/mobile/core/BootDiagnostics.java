package com.multirium.mobile.core;

import android.content.Context;
import android.os.Process;
import android.system.Os;
import android.util.Log;
import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;

/** A separate startup log for failures before the engine sets its storage path. */
public final class BootDiagnostics {
    private static File log;
    private BootDiagnostics() {}
    public static synchronized void install(Context context) {
        if (Process.is64Bit()) return;
        try {
            File dir = context.getExternalFilesDir(null);
            if (dir == null) return;
            log = new File(dir, "boot_log.txt");
            if (log.length() > 262144) {
                try (FileOutputStream stream = new FileOutputStream(log, false)) { }
            }
            Os.setenv("AXIOM_BOOT_LOG", log.getAbsolutePath(), true);
            mark("Application start; pid=" + Process.myPid() + "; ARM32");
            final Thread.UncaughtExceptionHandler old = Thread.getDefaultUncaughtExceptionHandler();
            if (old != null) Thread.setDefaultUncaughtExceptionHandler((thread, error) -> {
                mark("Java fatal: " + Log.getStackTraceString(error));
                old.uncaughtException(thread, error);
            });
        } catch (Exception e) { Log.w("AXIOM_BOOT", "Cannot initialize startup log", e); }
    }
    public static synchronized void mark(String message) {
        if (log == null) return;
        Log.i("AXIOM_BOOT", message);
        try (FileOutputStream stream = new FileOutputStream(log, true)) {
            stream.write(("[java32] " + message + "\n").getBytes(StandardCharsets.UTF_8));
        } catch (Exception e) { Log.w("AXIOM_BOOT", "Cannot append startup log", e); }
    }
}
