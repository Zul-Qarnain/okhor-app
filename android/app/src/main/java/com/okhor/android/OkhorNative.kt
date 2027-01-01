package com.okhor.android

/** JNI declarations for the C ABI in bridge/okhor_abi.h. */
object OkhorNative {
    private val bloodLoaded: Boolean = runCatching {
        System.loadLibrary("okhor")
    }.isSuccess

    internal val libraryLoaded: Boolean = bloodLoaded && runCatching {
        System.loadLibrary("okhor_jni")
    }.isSuccess

    val available: Boolean
        get() = libraryLoaded && nativeAvailable()

    external fun nativeAvailable(): Boolean
    external fun abiVersion(): Int
    external fun sessionNew(layout: String): Long
    external fun free(handle: Long)
    external fun feed(handle: Long, text: String): Int
    external fun backspace(handle: Long): Int
    external fun commit(handle: Long, index: Long): String?
    external fun input(handle: Long): String?
    external fun composition(handle: Long): String?
    external fun candidateCount(handle: Long): Int
    external fun candidate(handle: Long, index: Long): String?
    external fun setLayout(handle: Long, layout: String): Int
    external fun learn(handle: Long, typed: String, bangla: String): Int
    external fun userdictExport(handle: Long): String?
    external fun userdictImport(handle: Long, data: String): Int
    external fun reset(handle: Long): Int
    external fun shutdownNative()

    fun shutdown() {
        if (libraryLoaded) shutdownNative()
    }
}
