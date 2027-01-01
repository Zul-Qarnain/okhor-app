package com.okhor.android

/** Owns one native Blood session and mirrors its user dictionary to app storage. */
class NativeOkhorEngine(
    private val store: UserDictionaryStore
) : OkhorEngine {
    override val isNative: Boolean = true
    override val layout: InputLayout = InputLayout.PHONETIC

    private var handle: Long = OkhorNative.sessionNew(layout.id)

    override val snapshot: EngineSnapshot
        get() {
            if (handle == 0L) return EngineSnapshot("", "", emptyList())
            val raw = OkhorNative.input(handle).orEmpty()
            val composition = OkhorNative.composition(handle).orEmpty()
            val count = OkhorNative.candidateCount(handle).coerceIn(0, 9)
            val candidates = (0 until count).mapNotNull { index ->
                OkhorNative.candidate(handle, index.toLong())?.takeIf { it.isNotEmpty() }
            }
            return EngineSnapshot(raw, composition, candidates)
        }

    init {
        if (handle == 0L) throw IllegalStateException("okhor_session_new failed")
        val saved = store.read()
        if (saved.isNotEmpty()) OkhorNative.userdictImport(handle, saved)
    }

    override fun feed(text: String) {
        if (text.isNotEmpty()) OkhorNative.feed(handle, text)
    }

    override fun backspace() {
        OkhorNative.backspace(handle)
    }

    override fun reset() {
        OkhorNative.reset(handle)
    }

    override fun commit(index: Int): String {
        val text = OkhorNative.commit(handle, index.toLong()) ?: return ""
        OkhorNative.reset(handle)
        persist()
        return text
    }

    override fun close() {
        if (handle != 0L) {
            OkhorNative.free(handle)
            handle = 0L
        }
    }

    private fun persist() {
        if (handle == 0L) return
        OkhorNative.userdictExport(handle)?.let(store::write)
    }
}
