package com.okhor.android

import java.nio.file.Files
import org.junit.Assert.assertEquals
import org.junit.Test

class FallbackOkhorEngineTest {
    @Test
    fun avroExamplesCompose() {
        assertEquals("আমি", AvroTransliterator.compose("ami"))
        assertEquals("ভালো", AvroTransliterator.compose("bhalo"))
        assertEquals("বাংলা", AvroTransliterator.compose("bangla"))
    }

    @Test
    fun commitLearnsAndReloads() {
        val directory = Files.createTempDirectory("okhor-test").toFile()
        val file = directory.resolve("userdict.tsv")
        val store = UserDictionaryStore(file)
        val engine = FallbackOkhorEngine(store)
        "bhalo".forEach { engine.feed(it.toString()) }
        assertEquals("ভালো", engine.commit())

        val reloaded = FallbackOkhorEngine(UserDictionaryStore(file))
        "bhalo".forEach { reloaded.feed(it.toString()) }
        assertEquals("ভালো", reloaded.snapshot.candidates.first())
    }

    @Test
    fun backspaceRemovesOneRawCharacter() {
        val directory = Files.createTempDirectory("okhor-test").toFile()
        val engine = FallbackOkhorEngine(UserDictionaryStore(directory.resolve("userdict.tsv")))
        "ami".forEach { engine.feed(it.toString()) }
        engine.backspace()
        assertEquals("am", engine.rawInput)
    }

    @Test
    fun graphemeDeletionDoesNotSplitSurrogatePair() {
        assertEquals("A", GraphemeText.dropLast("A\uD83D\uDE00"))
        assertEquals(2, GraphemeText.lastLength("A\uD83D\uDE00"))
    }
}
