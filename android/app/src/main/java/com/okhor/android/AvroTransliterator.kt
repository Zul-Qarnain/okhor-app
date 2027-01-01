package com.okhor.android

/**
 * Small original rule-based Avro-style fallback, not the Blood dictionary engine.
 * TODO: replace with a complete clean-room Avro port when a native ARM64 build
 * cannot be supplied. The JNI engine is always preferred by EngineFactory.
 */
object AvroTransliterator {
    private const val VIRAMA = "્"

    private data class Vowel(val independent: String, val dependent: String)
    private enum class Kind { CONSONANT, VOWEL, OTHER }
    private data class Token(
        val kind: Kind,
        val text: String,
        val vowel: Vowel? = null
    )

    private val digraphs = mapOf(
        "kh" to "খ", "gh" to "ঘ", "ch" to "ছ", "jh" to "ঝ",
        "th" to "থ", "dh" to "ধ", "ph" to "ফ", "bh" to "ভ",
        "sh" to "শ", "ny" to "ঞ"
    )

    private val specials = mapOf("ng" to "ং")

    private val consonants = mapOf(
        'k' to "ক", 'g' to "গ", 'c' to "চ", 'j' to "জ",
        't' to "ত", 'd' to "ড", 'n' to "ন", 'p' to "প",
        'b' to "ব", 'm' to "ম", 'y' to "য", 'r' to "র",
        'l' to "ল", 's' to "স", 'h' to "হ", 'v' to "ভ",
        'f' to "ফ", 'q' to "ক", 'z' to "জ", 'x' to "ক্ষ"
    )

    private val vowels = mapOf(
        'a' to Vowel("আ", "া"),
        'i' to Vowel("ই", "ি"),
        'u' to Vowel("উ", "ু"),
        'e' to Vowel("এ", "ে"),
        'o' to Vowel("ও", "ো")
    )

    private val doubleVowels = mapOf(
        "aa" to Vowel("আ", "া"),
        "ii" to Vowel("ঈ", "ী"),
        "uu" to Vowel("ঊ", "ূ"),
        "ee" to Vowel("এ", "ে"),
        "oo" to Vowel("ও", "ো")
    )

    fun compose(raw: String): String {
        if (raw.isEmpty()) return ""
        val tokens = tokenize(raw.lowercase())
        val output = StringBuilder()
        var afterConsonant = false

        tokens.forEachIndexed { index, token ->
            when (token.kind) {
                Kind.CONSONANT -> {
                    output.append(token.text)
                    val next = tokens.getOrNull(index + 1)
                    if (next?.kind == Kind.CONSONANT) output.append(VIRAMA)
                    afterConsonant = true
                }
                Kind.VOWEL -> {
                    val vowel = token.vowel!!
                    output.append(if (afterConsonant) vowel.dependent else vowel.independent)
                    afterConsonant = false
                }
                Kind.OTHER -> {
                    output.append(token.text)
                    afterConsonant = false
                }
            }
        }
        return output.toString()
    }

    private fun tokenize(input: String): List<Token> {
        val result = mutableListOf<Token>()
        var index = 0
        while (index < input.length) {
            val pair = input.substring(index, minOf(index + 2, input.length))
            val digraph = digraphs[pair]
            val doubleVowel = doubleVowels[pair]
            val special = specials[pair]
            when {
                special != null -> {
                    result += Token(Kind.OTHER, special)
                    index += 2
                }
                digraph != null -> {
                    result += Token(Kind.CONSONANT, digraph)
                    index += 2
                }
                doubleVowel != null -> {
                    result += Token(Kind.VOWEL, pair, doubleVowel)
                    index += 2
                }
                else -> {
                    val char = input[index]
                    val consonant = consonants[char]
                    val vowel = vowels[char]
                    result += when {
                        consonant != null -> Token(Kind.CONSONANT, consonant)
                        vowel != null -> Token(Kind.VOWEL, char.toString(), vowel)
                        else -> Token(Kind.OTHER, char.toString())
                    }
                    index++
                }
            }
        }
        return result
    }
}
