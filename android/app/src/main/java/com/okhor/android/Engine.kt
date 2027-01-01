package com.okhor.android

enum class InputLayout(val id: String, val label: String) {
    PHONETIC("phonetic", "Avro Phonetic"),
    FIXED("fixed", "Fixed QWERTY")
}

data class EngineSnapshot(
    val rawInput: String,
    val composition: String,
    val candidates: List<String>
)

interface OkhorEngine : AutoCloseable {
    val isNative: Boolean
    val layout: InputLayout
    val snapshot: EngineSnapshot

    val rawInput: String
        get() = snapshot.rawInput

    fun feed(text: String)
    fun backspace()
    fun reset()
    fun commit(index: Int = 0): String

    override fun close() {}
}
