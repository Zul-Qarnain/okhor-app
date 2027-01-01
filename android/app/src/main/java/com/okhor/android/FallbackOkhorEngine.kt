package com.okhor.android

/** Pure-Kotlin fallback used only when libokhor cannot be loaded. */
class FallbackOkhorEngine(
    private val store: UserDictionaryStore,
    override val layout: InputLayout = InputLayout.PHONETIC
) : OkhorEngine {
    override val isNative: Boolean = false

    private var raw = ""
    private val learned = linkedMapOf<String, LinkedHashMap<String, Int>>()

    override val snapshot: EngineSnapshot
        get() {
            val composition = if (layout == InputLayout.FIXED) raw else AvroTransliterator.compose(raw)
            return EngineSnapshot(raw, composition, candidates())
        }

    init {
        loadDictionary()
    }

    override fun feed(text: String) {
        raw += text
    }

    override fun backspace() {
        raw = GraphemeText.dropLast(raw)
    }

    override fun reset() {
        raw = ""
    }

    override fun commit(index: Int): String {
        if (raw.isEmpty()) return ""
        val choices = candidates()
        val chosen = if (choices.isEmpty()) {
            snapshot.composition
        } else {
            choices[index.coerceIn(0, choices.lastIndex)]
        }
        if (layout == InputLayout.PHONETIC && chosen.isNotEmpty()) {
            learn(raw, chosen)
            persist()
        }
        raw = ""
        return chosen
    }

    override fun close() = Unit

    private fun candidates(): List<String> {
        if (raw.isEmpty() || layout == InputLayout.FIXED) return emptyList()
        val result = learned[raw]
            .orEmpty()
            .entries
            .sortedByDescending { it.value }
            .map { it.key }
            .toMutableList()
        val composition = AvroTransliterator.compose(raw)
        if (composition.isNotEmpty() && composition !in result) result += composition
        return result.take(9)
    }

    private fun learn(typed: String, bangla: String) {
        val entries = learned.getOrPut(typed) { linkedMapOf() }
        entries[bangla] = (entries[bangla] ?: 0) + 1
    }

    private fun loadDictionary() {
        store.read().lineSequence().forEach { line ->
            val fields = line.split('\t')
            if (fields.size >= 2 && fields[0].isNotEmpty() && fields[1].isNotEmpty()) {
                val count = fields.getOrNull(2)?.toIntOrNull()?.coerceAtLeast(1) ?: 1
                learned.getOrPut(fields[0]) { linkedMapOf() }[fields[1]] = count
            }
        }
    }

    private fun persist() {
        val text = buildString {
            learned.forEach { (typed, entries) ->
                entries.forEach { (bangla, count) ->
                    append(typed).append('\t').append(bangla).append('\t').append(count).append('\n')
                }
            }
        }
        store.write(text)
    }
}
