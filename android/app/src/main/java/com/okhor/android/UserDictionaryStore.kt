package com.okhor.android

import java.io.File
import java.io.IOException
import java.nio.file.Files
import java.nio.file.StandardCopyOption

/** Best-effort persistence in the IME app's private files directory. */
class UserDictionaryStore(private val file: File) {
    fun read(): String = try {
        if (file.exists()) file.readText(Charsets.UTF_8) else ""
    } catch (_: IOException) {
        ""
    }

    fun write(text: String) {
        try {
            file.parentFile?.mkdirs()
            val temporary = File(file.parentFile, file.name + ".tmp")
            temporary.writeText(text, Charsets.UTF_8)
            try {
                Files.move(
                    temporary.toPath(),
                    file.toPath(),
                    StandardCopyOption.REPLACE_EXISTING
                )
            } catch (_: IOException) {
                temporary.copyTo(file, overwrite = true)
                temporary.delete()
            }
        } catch (_: IOException) {
            // A read-only or full private storage must not crash the input method.
        }
    }
}
