package com.okhor.android

import java.text.BreakIterator

/** UTF-16-safe grapheme operations for InputConnection and fallback input. */
object GraphemeText {
    fun dropLast(text: String): String {
        if (text.isEmpty()) return text
        val iterator = BreakIterator.getCharacterInstance()
        iterator.setText(text)
        val end = iterator.last()
        val start = iterator.previous()
        return if (start == BreakIterator.DONE) "" else text.substring(0, start)
    }

    fun lastLength(text: String): Int {
        if (text.isEmpty()) return 0
        val iterator = BreakIterator.getCharacterInstance()
        iterator.setText(text)
        val end = iterator.last()
        val start = iterator.previous()
        return if (start == BreakIterator.DONE) end else end - start
    }
}
