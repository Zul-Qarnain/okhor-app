import UIKit

/// Okhor iOS keyboard extension.
///
/// A custom QWERTY board (three letter rows + digit-row
/// candidate picks, mirroring the desktop shells) with a
/// candidate bar. Typing feeds the engine; the live Bangla
/// composition is shown via `setMarkedText` (preedit) and
/// Space/Enter/candidate-tap commit the chosen candidate.
/// Layout button cycles Avro Phonetic -> Probhat -> National
/// -> Munir Optima -> Avro Easy -> Bornona (native engine
/// only). Requires "Allow Full Access" OFF — the engine is
/// fully on-device (no network capability is used at all).
final class KeyboardViewController: UIInputViewController {
    private var engine: OkhorEngine = makeOkhorEngine()
    private let layoutIds = ["phonetic", "probhat", "national",
                             "munir-optima", "avro-easy", "bornona"]
    private let layoutLabels = ["Avro Phonetic", "Probhat", "National",
                                "Munir Optima", "Avro Easy", "Bornona"]
    private var layoutIdx = 0
    private var composing = false

    private let statusLabel = UILabel()
    private let candidateBar = UIScrollView()
    private let candidateStack = UIStackView()
    private let board = UIStackView()

    override func viewDidLoad() {
        super.viewDidLoad()
        // Globe key switches keyboards even in a custom view.
        if self.needsInputModeSwitchKey {
            // shown as a button in the bottom row below
        }
        buildUI()
        refresh()
    }

    override func viewWillAppear(_ animated: Bool) {
        super.viewWillAppear(animated)
        refresh()
    }

    // MARK: UI construction

    private func buildUI() {
        view.backgroundColor = UIColor(white: 0.13, alpha: 1)

        statusLabel.textColor = .lightGray
        statusLabel.font = UIFont.systemFont(ofSize: 13)
        statusLabel.textAlignment = .center
        statusLabel.adjustsFontSizeToFitWidth = true

        candidateStack.axis = .horizontal
        candidateStack.spacing = 6
        candidateBar.showsHorizontalScrollIndicator = false
        candidateBar.addSubview(candidateStack)
        candidateStack.translatesAutoresizingMaskIntoConstraints = false
        NSLayoutConstraint.activate([
            candidateStack.leadingAnchor.constraint(equalTo: candidateBar.leadingAnchor),
            candidateStack.trailingAnchor.constraint(equalTo: candidateBar.trailingAnchor),
            candidateStack.topAnchor.constraint(equalTo: candidateBar.topAnchor),
            candidateStack.bottomAnchor.constraint(equalTo: candidateBar.bottomAnchor),
        ])

        board.axis = .vertical
        board.spacing = 6
        board.distribution = .fillEqually
        let rows = ["1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"]
        for (r, row) in rows.enumerated() {
            board.addArrangedSubview(keyRow(String(row), rowIndex: r))
        }
        board.addArrangedSubview(bottomRow())

        let root = UIStackView(arrangedSubviews: [candidateBar, statusLabel, board])
        root.axis = .vertical
        root.spacing = 4
        root.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(root)
        NSLayoutConstraint.activate([
            root.leadingAnchor.constraint(equalTo: view.leadingAnchor, constant: 4),
            root.trailingAnchor.constraint(equalTo: view.trailingAnchor, constant: -4),
            root.topAnchor.constraint(equalTo: view.topAnchor, constant: 4),
            root.bottomAnchor.constraint(equalTo: view.bottomAnchor, constant: 4),
            candidateBar.heightAnchor.constraint(equalToConstant: 36),
            board.heightAnchor.constraint(equalToConstant: 168),
        ])
    }

    private func keyRow(_ keys: String, rowIndex: Int) -> UIStackView {
        let row = UIStackView()
        row.axis = .horizontal
        row.spacing = 4
        row.distribution = .fillEqually
        for ch in keys {
            let title = String(ch)
            // Digit row doubles as candidate picks while composing.
            let action: Selector = (rowIndex == 0) ? #selector(digitTapped(_:)) : #selector(letterTapped(_:))
            row.addArrangedSubview(keyButton(title, action))
        }
        return row
    }

    private func bottomRow() -> UIStackView {
        let row = UIStackView()
        row.axis = .horizontal
        row.spacing = 4
        if needsInputModeSwitchKey {
            row.addArrangedSubview(keyButton("🌐", #selector(switchKeyboard(_:forEvent:)), events: .allTouchEvents))
        }
        row.addArrangedSubview(keyButton(layoutLabels[layoutIdx], #selector(layoutTapped(_:))))
        row.addArrangedSubview(keyButton("␣ space", #selector(spaceTapped(_:))))
        row.addArrangedSubview(keyButton("⌫", #selector(backspaceTapped(_:))))
        row.addArrangedSubview(keyButton("⏎", #selector(enterTapped(_:))))
        return row
    }

    private func keyButton(_ title: String, _ action: Selector, events: UIControl.Event = .touchUpInside) -> UIButton {
        let b = UIButton(type: .system)
        b.setTitle(title, for: .normal)
        b.setTitleColor(.white, for: .normal)
        b.titleLabel?.font = UIFont.systemFont(ofSize: 17)
        b.backgroundColor = UIColor(white: 0.28, alpha: 1)
        b.layer.cornerRadius = 6
        b.addTarget(self, action: action, for: events)
        b.accessibilityLabel = title
        return b
    }

    // MARK: actions

    @objc private func letterTapped(_ sender: UIButton) {
        guard let ch = sender.title(for: .normal) else { return }
        if !engine.isNative { // literal fallback: type as-is
            textDocumentProxy.insertText(ch)
            return
        }
        engine.feed(ch)
        refresh(marked: true)
    }

    @objc private func digitTapped(_ sender: UIButton) {
        guard let title = sender.title(for: .normal), let d = Int(title) else { return }
        if composing {
            let snap = engine.snapshot
            if d >= 1, d <= snap.candidates.count {
                commitPick(d - 1, trailingSpace: true)
                return
            }
        }
        if !engine.isNative {
            textDocumentProxy.insertText(title)
            return
        }
        engine.feed(title)
        refresh(marked: true)
    }

    @objc private func spaceTapped(_ sender: UIButton) {
        if composing { commitPick(0, trailingSpace: true) } else { textDocumentProxy.insertText(" ") }
    }

    @objc private func enterTapped(_ sender: UIButton) {
        if composing { commitPick(0, trailingSpace: false) }
        textDocumentProxy.insertText("\n")
    }

    @objc private func backspaceTapped(_ sender: UIButton) {
        if composing {
            engine.backspace()
            refresh(marked: true)
        } else {
            textDocumentProxy.deleteBackward()
        }
    }

    @objc private func layoutTapped(_ sender: UIButton) {
        guard engine.isNative else { return }
        layoutIdx = (layoutIdx + 1) % layoutIds.count
        engine.setLayout(layoutIds[layoutIdx])
        engine.reset()
        composing = false
        sender.setTitle(layoutLabels[layoutIdx], for: .normal)
        clearMarked()
        refresh()
    }

    @objc private func switchKeyboard(_ sender: UIButton, forEvent event: UIEvent) {
        handleInputModeList(from: view, with: event)
    }

    @objc private func candidateTapped(_ sender: UIButton) {
        commitPick(sender.tag, trailingSpace: true)
    }

    // MARK: engine <-> text document

    private func commitPick(_ index: Int, trailingSpace: Bool) {
        let text = engine.commit(index: index)
        clearMarked()
        composing = false
        if !text.isEmpty {
            textDocumentProxy.insertText(trailingSpace ? text + " " : text)
        } else if trailingSpace {
            textDocumentProxy.insertText(" ")
        }
        refresh()
    }

    private func clearMarked() {
        textDocumentProxy.setMarkedText("", selectedRange: NSRange(location: 0, length: 0))
    }

    private func refresh(marked: Bool = false) {
        let snap = engine.snapshot
        composing = engine.isNative && (!snap.composition.isEmpty || !snap.input.isEmpty)
        if marked, engine.isNative {
            textDocumentProxy.setMarkedText(
                snap.composition,
                selectedRange: NSRange(location: snap.composition.count, length: 0))
        }
        if engine.isNative {
            statusLabel.text = composing
                ? "\(layoutLabels[layoutIdx]) · \(snap.input) → \(snap.composition)"
                : "\(layoutLabels[layoutIdx]) · type English, read Bangla"
        } else {
            statusLabel.text = "Native engine unavailable — literal QWERTY"
        }
        rebuildCandidates(snap.candidates)
    }

    private func rebuildCandidates(_ candidates: [String]) {
        for v in candidateStack.arrangedSubviews {
            candidateStack.removeArrangedSubview(v)
            v.removeFromSuperview()
        }
        for (i, cand) in candidates.enumerated() {
            let b = UIButton(type: .system)
            b.setTitle("\(i + 1) \(cand)", for: .normal)
            b.setTitleColor(.white, for: .normal)
            b.titleLabel?.font = UIFont.systemFont(ofSize: 16)
            b.backgroundColor = UIColor(white: 0.22, alpha: 1)
            b.layer.cornerRadius = 6
            b.contentEdgeInsets = UIEdgeInsets(top: 4, left: 10, bottom: 4, right: 10)
            b.tag = i
            b.addTarget(self, action: #selector(candidateTapped(_:)), for: .touchUpInside)
            candidateStack.addArrangedSubview(b)
        }
    }
}
