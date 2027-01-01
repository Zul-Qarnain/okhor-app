package com.okhor.android

import android.content.Context
import java.io.File

object EngineFactory {
    fun create(context: Context, layout: InputLayout): OkhorEngine {
        val store = UserDictionaryStore(File(context.filesDir, "userdict.tsv"))
        if (layout == InputLayout.FIXED) return FallbackOkhorEngine(store, layout)

        val nativeAvailable = try {
            OkhorNative.available
        } catch (_: UnsatisfiedLinkError) {
            false
        }
        if (nativeAvailable) {
            try {
                return NativeOkhorEngine(store)
            } catch (_: Exception) {
                // Fall through to the explicit Kotlin fallback.
            } catch (_: UnsatisfiedLinkError) {
                // Fall through to the explicit Kotlin fallback.
            }
        }
        return FallbackOkhorEngine(store, layout)
    }
}
