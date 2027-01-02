package com.okhor.android

import android.inputmethodservice.InputMethodService
import android.view.KeyEvent
import android.view.View
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection

class OkhorInputMethodService : InputMethodService() {
    private lateinit var engine: OkhorEngine
    private var currentLayout = InputLayout.PHONETIC
    private var keyboard: KeyboardView? = null

    override fun onCreate() {
        super.onCreate()
        engine = EngineFactory.create(this, currentLayout)
    }

    override fun onCreateInputView(): View {
        val view = KeyboardView(this, ::handleAction)
        keyboard = view
        refresh()
        return view
    }

    override fun onStartInput(attribute: EditorInfo?, restarting: Boolean) {
        super.onStartInput(attribute, restarting)
        if (!restarting) engine.reset()
        refresh()
    }

    override fun onFinishInput() {
        currentInputConnection?.finishComposingText()
        engine.reset()
        refresh()
        super.onFinishInput()
    }

    override fun onEvaluateFullscreenMode(): Boolean = false

    override fun onDestroy() {
        engine.close()
        if (OkhorNative.libraryLoaded) OkhorNative.shutdown()
        super.onDestroy()
    }

    private fun handleAction(action: String) {
        val connection = currentInputConnection ?: return
        when {
            action == "layout" -> switchLayout()
            action == "backspace" -> backspace(connection)
            action == "space" -> space(connection)
            action == "enter" -> enter(connection)
            action.startsWith("candidate:") -> {
                action.substringAfter(':').toIntOrNull()?.let { pick(connection, it) }
            }
            action.length == 1 -> character(connection, action[0])
        }
        refresh()
    }

    private fun character(connection: InputConnection, char: Char) {
        engine.feed(char.toString())
        if (currentLayout == InputLayout.FIXED) {
            commitText(connection, engine.commit())
            return
        }

        val snapshot = engine.snapshot
        if (snapshot.rawInput.isEmpty()) {
            clearComposition(connection)
        } else {
            setComposingText(
                connection,
                snapshot.composition.ifEmpty { snapshot.rawInput }
            )
        }
    }

    private fun space(connection: InputConnection) {
        if (engine.rawInput.isEmpty()) {
            sendKey(connection, KeyEvent.KEYCODE_SPACE)
            return
        }
        val text = engine.commit()
        if (text.isNotEmpty()) commitText(connection, text + " ")
    }

    private fun enter(connection: InputConnection) {
        if (engine.rawInput.isNotEmpty()) {
            commitText(connection, engine.commit())
        }
        sendKey(connection, KeyEvent.KEYCODE_ENTER)
    }

    private fun pick(connection: InputConnection, index: Int) {
        if (engine.rawInput.isEmpty()) return
        val text = engine.commit(index)
        if (text.isNotEmpty()) commitText(connection, text + " ")
    }

    private fun backspace(connection: InputConnection) {
        if (engine.rawInput.isEmpty()) {
            deleteLastGrapheme(connection)
            return
        }
        engine.backspace()
        val snapshot = engine.snapshot
        if (snapshot.rawInput.isEmpty()) {
            clearComposition(connection)
        } else {
            setComposingText(
                connection,
                snapshot.composition.ifEmpty { snapshot.rawInput }
            )
        }
    }

    private fun switchLayout() {
        currentInputConnection?.let(::clearComposition)
        engine.reset()
        engine.close()
        currentLayout = if (currentLayout == InputLayout.PHONETIC) {
            InputLayout.FIXED
        } else {
            InputLayout.PHONETIC
        }
        engine = EngineFactory.create(this, currentLayout)
        refresh()
    }

    private fun clearComposition(connection: InputConnection) {
        setComposingText(connection, "")
        connection.finishComposingText()
    }

    private fun commitText(connection: InputConnection, text: String) {
        if (text.isNotEmpty()) connection.commitText(text, endPosition(text))
    }

    private fun setComposingText(connection: InputConnection, text: String) {
        connection.setComposingText(text, endPosition(text))
    }

    private fun endPosition(text: CharSequence): Int = text.length + 1

    private fun deleteLastGrapheme(connection: InputConnection) {
        val before = connection.getTextBeforeCursor(4096, 0) ?: return
        if (before.isEmpty()) return
        val length = GraphemeText.lastLength(before.toString()).coerceAtMost(before.length)
        if (length > 0) connection.deleteSurroundingText(length, 0)
    }

    private fun sendKey(connection: InputConnection, keyCode: Int) {
        connection.sendKeyEvent(KeyEvent(KeyEvent.ACTION_DOWN, keyCode))
        connection.sendKeyEvent(KeyEvent(KeyEvent.ACTION_UP, keyCode))
    }

    private fun refresh() {
        if (::engine.isInitialized) {
            keyboard?.show(engine.snapshot, currentLayout, engine.isNative)
        }
    }
}
