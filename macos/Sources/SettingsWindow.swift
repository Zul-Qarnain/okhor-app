import Cocoa
import InputMethodKit

/// Okhor macOS menu-bar extra + Settings window.
///
/// The InputMethodKit bundle is `LSBackgroundOnly`, so it has
/// no Dock icon and no main menu of its own. This file gives
/// it the two things users expect from a keyboard utility
/// (Avro/OpenBangla style):
///   * a menu-bar extra (অ status item) with layout switcher,
///     Settings and Quit, installed at launch, and
///   * a Settings window (layout, learn/autocorrect toggle,
///     candidate count, dark-by-default appearance follows the
///     system, learned-dictionary view/clear, and a typing-test
///     field with live composition + clickable candidates)
///     shown on demand.
///
/// Honest platform note: macOS shows the menu-bar title as
/// "অ" and turns the app into a regular (Dock-visible) app
/// only while the Settings window is open
/// (setActivationPolicy(.regular)), returning to .accessory
/// when it closes. If a macOS version hides status items for
/// background-only IMK bundles, the same menu is also
/// returned from `OkhorIMKController.menu()` (the input-menu
/// shown while Okhor is the active keyboard), so Settings
/// stays reachable either way. This cannot be exercised on a
/// Linux CI runner; the macos CI job proves it compiles and
/// links against AppKit/InputMethodKit.
final class OkhorShared: NSObject {
    static let shared = OkhorShared()

    static let layoutLabels = ["Avro Phonetic", "Probhat", "National",
                               "Munir Optima", "Avro Easy", "Bornona"]

    var layoutIdx = 0 {
        didSet { syncMenuChecks() }
    }
    var settingsWindowController: OkhorSettingsWindowController?
    private var statusItem: NSStatusItem?
    private var layoutItems: [NSMenuItem] = []

    /// Called once from main.swift after the IMKServer exists.
    func installStatusItem() {
        let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
        if let button = item.button {
            button.title = "অ"
            button.toolTip = "Okhor Bangla keyboard"
        }
        item.menu = buildMenu()
        statusItem = item
    }

    /// Menu for the IMK controller (fallback entry point).
    func controllerMenu() -> NSMenu {
        return buildMenu()
    }

    func buildMenu() -> NSMenu {
        let menu = NSMenu(title: "Okhor")
        let titleItem = NSMenuItem(title: "Okhor — \(Self.layoutLabels[layoutIdx])",
                                   action: nil, keyEquivalent: "")
        titleItem.isEnabled = false
        menu.addItem(titleItem)
        menu.addItem(.separator())

        let layoutMenu = NSMenu(title: "Layout")
        layoutItems = []
        for (i, label) in Self.layoutLabels.enumerated() {
            let mi = NSMenuItem(title: label, action: #selector(selectLayout(_:)),
                                keyEquivalent: "")
            mi.target = self
            mi.tag = i
            mi.state = (i == layoutIdx) ? .on : .off
            layoutItems.append(mi)
            layoutMenu.addItem(mi)
        }
        let layoutParent = NSMenuItem(title: "Layout", action: nil, keyEquivalent: "")
        layoutParent.submenu = layoutMenu
        menu.addItem(layoutParent)

        let settingsItem = NSMenuItem(title: "Settings…", action: #selector(openSettings(_:)),
                                      keyEquivalent: ",")
        settingsItem.target = self
        menu.addItem(settingsItem)
        let about = NSMenuItem(title: "About Okhor", action: #selector(showAbout(_:)),
                               keyEquivalent: "")
        about.target = self
        menu.addItem(about)
        menu.addItem(.separator())
        let quitItem = NSMenuItem(title: "Quit Okhor", action: #selector(quitApp(_:)),
                                  keyEquivalent: "q")
        quitItem.target = self
        menu.addItem(quitItem)
        return menu
    }

    private func syncMenuChecks() {
        for (i, mi) in layoutItems.enumerated() {
            mi.state = (i == layoutIdx) ? .on : .off
        }
    }

    @objc func selectLayout(_ sender: NSMenuItem) {
        layoutIdx = sender.tag
        if settingsWindowController == nil {
            settingsWindowController = OkhorSettingsWindowController()
        }
        settingsWindowController?.applyLayout(sender.tag)
    }

    @objc func openSettings(_ sender: Any?) {
        if settingsWindowController == nil {
            settingsWindowController = OkhorSettingsWindowController()
        }
        settingsWindowController?.showWindow(sender)
    }

    @objc func showAbout(_ sender: Any?) {
        NSApp.orderFrontStandardAboutPanel(sender)
    }

    @objc func quitApp(_ sender: Any?) {
        NSApp.terminate(sender)
    }
}

/// Settings window: its own EngineBridge session (the IMK
/// controller keeps its typing session; the learned
/// dictionary is shared through the same userdict.tsv file
/// EngineBridge already loads/saves).
final class OkhorSettingsWindowController: NSWindowController, NSTextFieldDelegate, NSWindowDelegate {
    let engine = EngineBridge()
    var output = ""

    private let layoutPopup = NSPopUpButton()
    private let learnCheckbox = NSButton(checkboxWithTitle: "Autocorrect: learn committed words", target: nil, action: nil)
    private let candidateStepper = NSStepper()
    private let candidateLabel = NSTextField(labelWithString: "6")
    private let typeField = NSTextField()
    private let compositionLabel = NSTextField(labelWithString: "→")
    private var candidateButtons: [NSButton] = []
    private let candidateStack = NSStackView()
    private let outputView = NSTextView()
    private let userdictView = NSTextView()
    private let statusLabel = NSTextField(labelWithString: "")

    init() {
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 560, height: 640),
                              styleMask: [.titled, .closable, .resizable, .miniaturizable],
                              backing: .buffered, defer: false)
        window.title = "Okhor Settings — অক্ষর"
        window.isReleasedWhenClosed = false
        super.init(window: window)
        window.delegate = self
        buildUI()
        applyLayout(OkhorShared.shared.layoutIdx)
        learnCheckbox.state = .on
        candidateStepper.intValue = 6
        candidateLabel.stringValue = "6"
        refreshComposition()
        refreshUserdict()
        if !engine.ok {
            statusLabel.stringValue = "Engine (libokhor.dylib) not loaded — typing test unavailable."
        }
    }

    required init?(coder: NSCoder) { fatalError("init(coder:) not used") }

    override func showWindow(_ sender: Any?) {
        // Become a regular app while Settings is open so the
        // window can take focus/keyboard input; back to
        // accessory (menu-bar only) on close.
        NSApp.setActivationPolicy(.regular)
        NSApp.activate(ignoringOtherApps: true)
        super.showWindow(sender)
        window?.makeKeyAndOrderFront(sender)
        typeField.becomeFirstResponder()
    }

    func windowWillClose(_ notification: Notification) {
        NSApp.setActivationPolicy(.accessory)
    }

    private func buildUI() {
        guard let content = window?.contentView else { return }
        content.wantsLayer = true

        let title = NSTextField(labelWithString: "Okhor — type English, read Bangla. The keyboard works in every app; this is its control centre.")
        title.lineBreakMode = .byWordWrapping
        title.maximumNumberOfLines = 2

        for (i, label) in OkhorShared.layoutLabels.enumerated() {
            layoutPopup.addItem(withTitle: label)
            _ = i
        }
        layoutPopup.target = self
        layoutPopup.action = #selector(layoutChanged(_:))
        let layoutRow = row("Layout:", layoutPopup)

        learnCheckbox.target = self
        learnCheckbox.action = #selector(learnToggled(_:))
        let learnRow = row("", learnCheckbox)

        candidateStepper.minValue = 1
        candidateStepper.maxValue = 9
        candidateStepper.increment = 1
        candidateStepper.target = self
        candidateStepper.action = #selector(candidateCountChanged(_:))
        let candRow = NSStackView()
        candRow.orientation = .horizontal
        candRow.spacing = 8
        candRow.addArrangedSubview(NSTextField(labelWithString: "Candidates shown:"))
        candRow.addArrangedSubview(candidateStepper)
        candRow.addArrangedSubview(candidateLabel)
        candRow.addArrangedSubview(NSView())

        typeField.placeholderString = "type here, e.g. ami bangla bhalobashi"
        typeField.delegate = self
        compositionLabel.font = NSFont.boldSystemFont(ofSize: 18)
        candidateStack.orientation = .horizontal
        candidateStack.spacing = 6
        candidateStack.edgeInsets = NSEdgeInsets(top: 2, left: 0, bottom: 2, right: 0)

        outputView.isEditable = false
        outputView.font = NSFont.systemFont(ofSize: 13)
        outputView.minSize = NSSize(width: 0, height: 70)
        outputView.maxSize = NSSize(width: CGFloat.greatestFiniteMagnitude, height: CGFloat.greatestFiniteMagnitude)
        let outputScroll = NSScrollView()
        outputScroll.hasVerticalScroller = true
        outputScroll.documentView = outputView

        userdictView.isEditable = false
        userdictView.font = NSFont.systemFont(ofSize: 12)
        let dictScroll = NSScrollView()
        dictScroll.hasVerticalScroller = true
        dictScroll.documentView = userdictView
        dictScroll.minSize = NSSize(width: 0, height: 90)

        let clearDict = NSButton(title: "Clear learned dictionary", target: self, action: #selector(clearUserdict(_:)))
        let dictButtons = NSStackView()
        dictButtons.orientation = .horizontal
        dictButtons.spacing = 8
        dictButtons.addArrangedSubview(clearDict)
        dictButtons.addArrangedSubview(NSView())

        let stack = NSStackView()
        stack.orientation = .vertical
        stack.alignment = .leading
        stack.spacing = 10
        stack.edgeInsets = NSEdgeInsets(top: 16, left: 16, bottom: 16, right: 16)
        for v in [title, layoutRow, learnRow, candRow, sectionTitle("Typing test (live)"),
                  typeField, compositionLabel, candidateStack, outputScroll,
                  sectionTitle("Learned dictionary"), dictScroll, dictButtons, statusLabel] as [NSView] {
            if v is NSScrollView {
                (v as! NSScrollView).translatesAutoresizingMaskIntoConstraints = false
                v.widthAnchor.constraint(equalTo: stack.widthAnchor, constant: -32).isActive = true
            }
            stack.addArrangedSubview(v)
        }
        typeField.widthAnchor.constraint(equalTo: stack.widthAnchor, constant: -32).isActive = true
        compositionLabel.widthAnchor.constraint(equalTo: stack.widthAnchor, constant: -32).isActive = true
        candidateStack.widthAnchor.constraint(equalTo: stack.widthAnchor, constant: -32).isActive = true
        content.addSubview(stack)
        stack.translatesAutoresizingMaskIntoConstraints = false
        NSLayoutConstraint.activate([
            stack.topAnchor.constraint(equalTo: content.topAnchor),
            stack.bottomAnchor.constraint(equalTo: content.bottomAnchor),
            stack.leadingAnchor.constraint(equalTo: content.leadingAnchor),
            stack.trailingAnchor.constraint(equalTo: content.trailingAnchor),
        ])
        loadMenuItem()
    }

    private func loadMenuItem() {}  // (menu wiring lives in OkhorShared)

    private func sectionTitle(_ s: String) -> NSTextField {
        let f = NSTextField(labelWithString: s)
        f.font = NSFont.boldSystemFont(ofSize: 13)
        return f
    }

    private func row(_ label: String, _ control: NSView) -> NSStackView {
        let r = NSStackView()
        r.orientation = .horizontal
        r.spacing = 8
        r.addArrangedSubview(NSTextField(labelWithString: label))
        r.addArrangedSubview(control)
        r.addArrangedSubview(NSView())
        return r
    }

    // MARK: settings actions

    func applyLayout(_ index: Int) {
        guard index >= 0, index < OkhorShared.layoutLabels.count else { return }
        OkhorShared.shared.layoutIdx = index
        layoutPopup.selectItem(at: index)
        engine.setLayoutByIndex(index)
        refreshComposition()
    }

    @objc func layoutChanged(_ sender: NSPopUpButton) {
        applyLayout(sender.indexOfSelectedItem)
        statusLabel.stringValue = "Layout: \(OkhorShared.layoutLabels[sender.indexOfSelectedItem])"
    }

    @objc func learnToggled(_ sender: NSButton) {
        statusLabel.stringValue = sender.state == .on
            ? "Autocorrect/learn: on"
            : "Autocorrect off: commits are not learned"
    }

    @objc func candidateCountChanged(_ sender: NSStepper) {
        candidateLabel.stringValue = "\(sender.intValue)"
        refreshComposition()
    }

    @objc func clearUserdict(_ sender: NSButton) {
        let alert = NSAlert()
        alert.messageText = "Clear learned dictionary?"
        alert.informativeText = "Forget every word Okhor learned from your typing? This cannot be undone."
        alert.addButton(withTitle: "Clear")
        alert.addButton(withTitle: "Cancel")
        if alert.runModal() == .alertFirstButtonReturn {
            importUserdict("")
            saveUserdictFile("")
            refreshUserdict()
            statusLabel.stringValue = "Learned dictionary cleared."
        }
    }

    // MARK: typing test

    func controlTextDidChange(_ obj: Notification) {
        guard engine.ok, let field = obj.object as? NSTextField else { return }
        var text = field.stringValue

        // Trailing space/newline commits the top candidate
        // (same rule as the IMK controller).
        if text.hasSuffix(" ") || text.hasSuffix("\n") {
            let trailingSpace = text.hasSuffix(" ")
            text = String(text.dropLast())
            commitPick(0, trailingSpace: trailingSpace)
            field.stringValue = ""
            return
        }

        // Sync raw input: feed appended text, backspace removed.
        let current = engine.inputText()
        if text.hasPrefix(current) {
            let suffix = String(text.dropFirst(current.count))
            if !suffix.isEmpty { engine.feedKey(suffix) }
        } else if current.hasPrefix(text) {
            for _ in 0..<(current.count - text.count) {
                _ = engine.backspace?(engine.handle)
            }
        } else {
            _ = engine.reset?(engine.handle)
            engine.feedKey(text)
        }
        refreshComposition()
    }

    func control(_ control: NSControl, textView: NSTextView, doCommandBy selector: Selector) -> Bool {
        // Escape clears the composition being typed.
        if selector == #selector(NSResponder.cancelOperation(_:)) {
            _ = engine.reset?(engine.handle)
            typeField.stringValue = ""
            refreshComposition()
            return true
        }
        return false
    }

    private func commitPick(_ index: Int, trailingSpace: Bool) {
        guard engine.ok, !engine.inputText().isEmpty else { return }
        let learn = learnCheckbox.state == .on
        let before = learn ? "" : exportUserdict()
        let committed = engine.commitPick(index)
        if !learn { importUserdict(before) }
        output += committed + (trailingSpace ? " " : "")
        outputView.string = output
        if learn { saveUserdictFile(exportUserdict()) }
        refreshUserdict()
        refreshComposition()
        statusLabel.stringValue = "committed: \(committed)\(learn ? "" : " (not learned — autocorrect off)")"
    }

    @objc func pickCandidate(_ sender: NSButton) {
        commitPick(sender.tag, trailingSpace: true)
        typeField.stringValue = ""
        typeField.becomeFirstResponder()
    }

    private func refreshComposition() {
        guard engine.ok else { return }
        let comp = engine.composition()
        compositionLabel.stringValue = comp.isEmpty ? "→ (type English)" : "→ \(comp)"
        for b in candidateButtons { b.removeFromSuperview() }
        candidateButtons = []
        let cands = engine.candidates(limit: candidateStepper.intValue)
        for (i, c) in cands.enumerated() {
            let b = NSButton(title: "\(i + 1). \(c)", target: self, action: #selector(pickCandidate(_:)))
            b.tag = i
            b.bezelStyle = .rounded
            candidateStack.addArrangedSubview(b)
            candidateButtons.append(b)
        }
    }

    // MARK: userdict file (same path EngineBridge uses)

    private var userdictPath: URL {
        let base = FileManager.default.urls(for: .applicationSupportDirectory,
                                            in: .userDomainMask).first!
        return base.appendingPathComponent("Okhor/userdict.tsv")
    }

    private func exportUserdict() -> String {
        guard let exportFn = engine.exportFn, engine.handle != 0 else { return "" }
        var buf = [UInt8](repeating: 0, count: 65536)
        let n = buf.withUnsafeMutableBufferPointer { exportFn(engine.handle, $0.baseAddress, $0.count) }
        guard n > 0 else { return "" }
        return String(bytes: buf[..<Int(n)], encoding: .utf8) ?? ""
    }

    private func importUserdict(_ text: String) {
        guard let importFn = engine.importFn, engine.handle != 0 else { return }
        let bytes = [UInt8](text.utf8)
        _ = bytes.withUnsafeBufferPointer { importFn(engine.handle, $0.baseAddress, text.utf8.count) }
    }

    private func saveUserdictFile(_ text: String) {
        try? FileManager.default.createDirectory(
            at: userdictPath.deletingLastPathComponent(),
            withIntermediateDirectories: true)
        try? text.write(to: userdictPath, atomically: true, encoding: .utf8)
    }

    private func refreshUserdict() {
        let tsv = exportUserdict()
        var lines: [String] = []
        for line in tsv.split(separator: "\n", omittingEmptySubsequences: true) {
            let cols = line.split(separator: "\t", omittingEmptySubsequences: false)
            if cols.count >= 2 {
                lines.append("\(cols[0])  →  \(cols[1])\(cols.count >= 3 ? "  (×\(cols[2]))" : "")")
            } else {
                lines.append(String(line))
            }
        }
        userdictView.string = lines.joined(separator: "\n")
    }
}
