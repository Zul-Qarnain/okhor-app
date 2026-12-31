# Changelog

## [0.1.0] — 2026-12-31

First release: a Bangla typing app on Blood's first-party
`pkg/tui`, over the Okhor engine v0.5.0 (git dep
`github:Zul-Qarnain/blood-okhor@v0.5.0`).

- Live Avro Phonetic composition through the engine session
  API, with a ranked candidate bar (click or keys 1–6).
- Space/Enter commits and learns typed→committed pairs into
  a user dictionary persisted as TSV (`okhor-userdict.tsv`,
  `$OKHOR_USERDICT` override), reloaded at startup.
- Layout switcher: Avro Phonetic + Probhat, National, Munir
  Optima, Avro Easy, Bornona (chips or Ctrl+T).
- Committed-output area; Ctrl+Y / Copy chip exports to
  `okhor-output.txt` (no text-clipboard API in
  `pkg/ui.desktop`; see README "Clipboard").
- Bijoy output/copy toggle (Ctrl+B, `unicode_to_bijoy`),
  dark-default theme with light toggle (Ctrl+G).
- Grapheme-safe Backspace, word Backspace (Ctrl+Backspace /
  Ctrl+W), Ctrl+U clear input, paste support.
- Status line: app/engine versions, 213,849-word dictionary
  count, learned count, active layout.
- `--help` / `--version` handled before the UI opens.
- Headless verification: `blood check`, `blood lint` (0),
  11 unit tests (state logic + `tui.TestApp` draw/key tests),
  binary build, and a real-pty smoke run on the build VPS.

Why `pkg/tui` and not the native-window `pkg/ui`: on the
verification VPS `pkg/ui` builds but cannot run (no
wgpu-native v29 renderer — binaries exit 2; no display,
no Bengali font). See README "Why a terminal UI" for the
exact evidence. The pure state layer (`src/state.blood`)
is front-end agnostic for a future `pkg/ui` shell.
