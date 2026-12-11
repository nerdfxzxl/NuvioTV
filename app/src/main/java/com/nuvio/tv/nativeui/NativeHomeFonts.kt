package com.nuvio.tv.nativeui

import android.content.Context
import java.io.File

/** Original Legacy font assets, staged by the hash-checked build script.
 * Never fetch fonts on the render thread or at application runtime. */
internal object NativeHomeFonts {
    private val names = arrayOf(
        "InterDisplay-Regular.ttf", "InterDisplay-Medium.ttf", "InterDisplay-Bold.ttf",
        "JetBrainsMonoNL-Regular.ttf", "JetBrainsMonoNL-SemiBold.ttf", "Montserrat-ExtraLight-Relogio.ttf"
    )
    @Synchronized fun load(context: Context): Array<String?> {
        val dir = File(context.filesDir, "reborn-home-fonts-v1").apply { mkdirs() }
        return Array(names.size) { i ->
            val file = File(dir,names[i])
            if (!file.isFile || file.length()==0L) {
                val tmp=File.createTempFile("font-", ".tmp", dir)
                try {
                    context.assets.open("reborn-home/fonts/"+names[i]).use { input ->
                        tmp.outputStream().use { input.copyTo(it) }
                    }
                    check(tmp.length()>0 && tmp.renameTo(file))
                } finally { tmp.delete() }
            }
            file.absolutePath
        }
    }
}
