package com.multirium.mobile.launcher

import java.io.File
import android.content.Context
import android.util.Log

object Utils {
    // Match the native mode marker; use exact names first, then an unambiguous ASCII-insensitive match.
    private fun child(parent: File, name: String): File? {
        val direct = File(parent, name)
        if (direct.exists()) return direct
        return parent.listFiles()?.filter { it.name.equals(name, ignoreCase = true) }?.singleOrNull()
    }

    @JvmStatic
    fun hasNewCache(root: File?): Boolean {
        if (root == null) return false
        val models = child(root, "models") ?: return false
        return models.isDirectory && child(models, "imglist.dat")?.isFile == true
    }

    // AXIOM-only user settings; no old game assets are copied into the LR tree.
    @JvmStatic
    fun prepareClientSettings(context: Context) {
        val root = context.getExternalFilesDir(null) ?: return
        if (!hasNewCache(root)) return
        try {
            val dir = File(root, "SAMP")
            if (!dir.exists() && !dir.mkdirs()) return
            val ini = File(dir, "settings.ini")
            if (!ini.exists()) {
                context.assets.open("settings.ini").use { input -> ini.outputStream().use { input.copyTo(it) } }
            }
        } catch (e: Exception) { Log.e("AXIOM_CACHE", "Cannot prepare AXIOM settings", e) }
    }

    @JvmStatic
    val isGameInstalled: Boolean
        get() {
            val str: String = Config.GAME_PATH ?: return false
            val file = File("$str/anim/")
            val file2 = File("$str/audio/")
            val file3 = File("$str/data/")
            val file4 = File("$str/models/")
            val file5 = File("$str/texdb/")
            val file6 = File("$str/SAMP/", "settings.ini")
            // New-cache mode does not require the legacy texdb layout. The AXIOM
            // client settings are still required; an incomplete new cache must not trigger old download.
            if (hasNewCache(File(str))) return file6.isFile
            return file.exists() && file2.exists() && file3.exists() && file4.exists() && file5.exists() && file6.exists()
        }
}