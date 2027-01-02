import Cocoa
import InputMethodKit

/// Okhor macOS input method controller (InputMethodKit).
///
/// Thin shell over EngineBridge (libokhor C ABI): printable
/// keys feed the engine and show as marked (preedit) text
/// with an IMKCandidates window; Space/Enter commit the top
/// candidate (learning it), keys 1-9 pick a candidate while
/// composing, Delete edits, Escape cancels. Ctrl+Option+T
/// cycles the layout (Avro Phonetic, Probhat, National,
/// Munir Optima, Avro Easy, Bornona).
@objc(OkhorIMKController)
class OkhorIMKController: IMKInputController {
    var engine = EngineBridge()
    var layoutIdx = 0
    let candidateWindow: IMKCandidates?

    override init(server: IMKServer!, delegate: Any!, client: Any!) {
        candidateWindow = IMKCandidates(server: server, panelType: kIMKScrollingGridCandidatePanel)
        super.init(server: server, delegate: delegate, client: client)
    }

    // IMKCandidates data source: the candidate window asks the
    // controller for the current candidates (candidates_).
    override func candidates(_ sender: Any!) -> [Any]! {
        return engine.candidates().map { NSAttributedString(string: $0) }
    }

    // The window only displays; picks happen via digit keys
    // in handle() (candidateSelected mirrors that flow for
    // window clicks: matching text index is committed).
    override func candidateSelected(_ candidateString: NSAttributedString!) {
        guard let client = self.client() else { return }
        let text = candidateString.string
        let cands = engine.candidates()
        if let idx = cands.firstIndex(of: text) {
            commit(client: client, index: idx)
        }
    }

    override func commitComposition(_ sender: Any!) {
        // System commit request (e.g. app switch): commit top.
        guard let client = self.client(), engine.ok,
              !engine.inputText().isEmpty else { return }
        let text = engine.commitPick(0)
        if !text.isEmpty {
            client.insertText(text,
                              replacementRange: NSRange(location: NSNotFound, length: 0))
        }
        clearMarked(client: client)
        candidateWindow?.hide()
    }

    override func handle(_ event: NSEvent!, client sender: Any!) -> Bool {
        guard let event = event, let client = sender as? IMKTextInput, engine.ok else { return false }
        let flags = event.modifierFlags
        let composing = !engine.inputText().isEmpty

        // Ctrl+Option+T: cycle layout.
        if flags.contains(.control), flags.contains(.option),
           event.keyCode == 17 {  // 't'
            layoutIdx = (layoutIdx + 1) % 6
            engine.setLayoutByIndex(layoutIdx)
            if composing { refresh(client: client) }
            return true
        }
        if flags.contains(.command) || flags.contains(.control) { return false }

        switch event.keyCode {
        case 51, 117:  // Delete (backwards) / forward delete
            if composing {
                _ = engine.backspace?(engine.handle)
                refresh(client: client)
                return true
            }
            return false
        case 53:  // Escape
            if composing {
                _ = engine.reset?(engine.handle)
                clearMarked(client: client)
                candidateWindow?.hide()
                return true
            }
            return false
        case 49:  // Space
            if composing { commit(client: client, index: 0); return true }
            return false
        case 36, 76:  // Return / Enter
            if composing { commit(client: client, index: 0); return true }
            return false
        default:
            break
        }

        guard let chars = event.characters, chars.count == 1,
              let ch = chars.first, ch != " " else { return false }

        if composing, ch.isNumber, ch != "0",
           let digit = ch.wholeNumberValue, digit >= 1 {
            let idx = digit - 1
            if idx < engine.candidates().count {
                commit(client: client, index: idx)
                return true
            }
        }
        if engine.feedKey(String(ch)) {
            refresh(client: client)
            return true
        }
        return false
    }

    override func deactivateServer(_ sender: Any!) {
        commitComposition(sender)
        super.deactivateServer(sender)
    }

    // -- helpers ------------------------------------------------------
    func refresh(client: IMKTextInput) {
        let pre = engine.composition()
        if pre.isEmpty {
            clearMarked(client: client)
            candidateWindow?.hide()
            return
        }
        let attr = NSAttributedString(string: pre, attributes: [
            .underlineStyle: NSNumber(value: NSUnderlineStyle.single.rawValue)
        ])
        client.setMarkedText(attr,
                             selectionRange: NSRange(location: 0, length: (pre as NSString).length),
                             replacementRange: NSRange(location: NSNotFound, length: 0))
        let cands = engine.candidates()
        if cands.count >= 2, let cw = candidateWindow {
            cw.setCandidateData(cands.map { NSAttributedString(string: $0) })
            cw.update()
            cw.show(kIMKLocateCandidatesBelowHint)
        } else {
            candidateWindow?.hide()
        }
    }

    func commit(client: IMKTextInput, index: Int) {
        let text = engine.commitPick(index)
        clearMarked(client: client)
        if !text.isEmpty {
            client.insertText(text,
                              replacementRange: NSRange(location: NSNotFound, length: 0))
        }
        candidateWindow?.hide()
    }

    // Menu shown for this input method: layout switch + Quit.
    // (v0.6.0: minimal registration shim only — the old Swift
    // menu-bar extra / Settings window is gone; the settings
    // GUI is the Blood pkg/ui binary, okhor-gui, shipped in
    // the same zip.)
    override func menu() -> NSMenu! {
        let labels = ["Avro Phonetic", "Probhat", "National",
                      "Munir Optima", "Avro Easy", "Bornona"]
        let m = NSMenu(title: "Okhor")
        for (i, label) in labels.enumerated() {
            let item = NSMenuItem(title: label, action: #selector(selectLayout(_:)),
                                  keyEquivalent: "")
            item.tag = i
            item.state = (i == layoutIdx) ? .on : .off
            item.target = self
            m.addItem(item)
        }
        m.addItem(.separator())
        m.addItem(NSMenuItem(title: "Quit Okhor",
                             action: #selector(quitSelf), keyEquivalent: ""))
        return m
    }

    @objc func selectLayout(_ sender: NSMenuItem) {
        layoutIdx = sender.tag
        engine.setLayoutByIndex(layoutIdx)
    }

    @objc func quitSelf() {
        NSApp.terminate(nil)
    }

    func clearMarked(client: IMKTextInput) {
        client.setMarkedText("", selectionRange: NSRange(location: 0, length: 0),
                             replacementRange: NSRange(location: NSNotFound, length: 0))
    }
}
