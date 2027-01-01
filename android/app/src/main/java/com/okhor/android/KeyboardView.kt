package com.okhor.android

import android.content.Context
import android.graphics.Color
import android.util.TypedValue
import android.view.Gravity
import android.widget.Button
import android.widget.FrameLayout
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.TextView

/** Platform-only keyboard view; no XML layout or AndroidX widgets are needed. */
class KeyboardView(
    context: Context,
    private val onAction: (String) -> Unit
) : LinearLayout(context) {
    private val backgroundColor = Color.rgb(18, 18, 18)
    private val keyColor = Color.rgb(45, 45, 45)
    private val candidateColor = Color.rgb(35, 35, 35)
    private val textColor = Color.rgb(250, 250, 250)
    private val mutedColor = Color.rgb(176, 190, 197)

    private val compositionView = TextView(context)
    private val candidateRow = LinearLayout(context)
    private val layoutButton = Button(context)

    init {
        orientation = VERTICAL
        setBackgroundColor(backgroundColor)
        layoutParams = LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT
        )
        addStatusRow()
        addCandidateBar()
        addKeyRows()
    }

    fun show(snapshot: EngineSnapshot, layout: InputLayout, isNative: Boolean) {
        val engineName = if (isNative) "Blood / JNI" else "Kotlin fallback"
        compositionView.text = when {
            snapshot.composition.isNotEmpty() -> snapshot.composition
            layout == InputLayout.FIXED -> "Fixed QWERTY / literal ASCII"
            else -> "Okhor / $engineName"
        }
        compositionView.setTextColor(if (snapshot.composition.isNotEmpty()) textColor else mutedColor)
        layoutButton.text = if (layout == InputLayout.PHONETIC) "Fixed" else "Phonetic"

        candidateRow.removeAllViews()
        if (layout != InputLayout.PHONETIC) return
        snapshot.candidates.take(9).forEachIndexed { index, candidate ->
            val button = makeButton("${index + 1}. $candidate")
            button.setOnClickListener { onAction("candidate:$index") }
            candidateRow.addView(
                button,
                LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.WRAP_CONTENT,
                    LinearLayout.LayoutParams.MATCH_PARENT
                )
            )
        }
    }

    private fun addStatusRow() {
        val row = LinearLayout(context)
        row.orientation = HORIZONTAL
        row.gravity = Gravity.CENTER_VERTICAL
        row.setPadding(dp(8), dp(4), dp(8), dp(4))

        compositionView.textSize = 18f
        compositionView.setTextColor(mutedColor)
        row.addView(
            compositionView,
            LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f)
        )

        styleButton(layoutButton)
        layoutButton.setOnClickListener { onAction("layout") }
        row.addView(
            layoutButton,
            LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                dp(44)
            )
        )
        addView(row, LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT
        ))
    }

    private fun addCandidateBar() {
        candidateRow.orientation = HORIZONTAL
        candidateRow.gravity = Gravity.CENTER_VERTICAL
        candidateRow.setPadding(dp(4), 0, dp(4), 0)
        val scroll = HorizontalScrollView(context)
        scroll.setBackgroundColor(candidateColor)
        scroll.isFillViewport = true
        scroll.addView(
            candidateRow,
            FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                dp(48)
            )
        )
        addView(scroll, LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            dp(52)
        ))
    }

    private fun addKeyRows() {
        addKeyRow(listOf(
            "q" to "q", "w" to "w", "e" to "e", "r" to "r", "t" to "t",
            "y" to "y", "u" to "u", "i" to "i", "o" to "o", "p" to "p"
        ))
        addKeyRow(listOf(
            "a" to "a", "s" to "s", "d" to "d", "f" to "f", "g" to "g",
            "h" to "h", "j" to "j", "k" to "k", "l" to "l", "Bksp" to "backspace"
        ))
        addKeyRow(listOf(
            "z" to "z", "x" to "x", "c" to "c", "v" to "v", "b" to "b",
            "n" to "n", "m" to "m", "Layout" to "layout", "Enter" to "enter"
        ))

        val space = makeButton("Space")
        space.setOnClickListener { onAction("space") }
        addView(space, LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            dp(52)
        ))
    }

    private fun addKeyRow(keys: List<Pair<String, String>>) {
        val row = LinearLayout(context)
        row.orientation = HORIZONTAL
        row.setPadding(dp(2), dp(2), dp(2), dp(2))
        keys.forEach { (label, action) ->
            val button = makeButton(label)
            button.setOnClickListener { onAction(action) }
            row.addView(button, LinearLayout.LayoutParams(0, dp(48), 1f))
        }
        addView(row, LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT
        ))
    }

    private fun makeButton(label: String): Button {
        val button = Button(context)
        button.text = label
        styleButton(button)
        return button
    }

    private fun styleButton(button: Button) {
        button.setBackgroundColor(keyColor)
        button.setTextColor(textColor)
        button.textSize = 16f
        button.setAllCaps(false)
        button.minWidth = 0
        button.minimumWidth = 0
        button.minHeight = 0
        button.minimumHeight = 0
        button.setPadding(dp(4), dp(2), dp(4), dp(2))
    }

    private fun dp(value: Int): Int = TypedValue.applyDimension(
        TypedValue.COMPLEX_UNIT_DIP,
        value.toFloat(),
        resources.displayMetrics
    ).toInt()
}
