# Okhor App — অক্ষর

A Bangla typing app written in [Blood](https://blood.supply), on Blood's
first-party terminal UI (`pkg/tui`), powered by the
[Okhor engine](https://github.com/Zul-Qarnain/blood-okhor) v0.5.0
(`blood pkg add github:Zul-Qarnain/blood-okhor@v0.5.0 --name okhor`).
Type English — Avro Phonetic by default — and read live Bangla
composition with ranked candidates. Space commits a word and
*learns* it; number keys (1–6) or a click pick a candidate.

## Run

Needs a Blood 0.0.27 toolchain, then:

```sh
blood pkg fetch
blood run okhorapp.main
# or build a binary:
blood build okhorapp.main -o okhor-app
./okhor-app
./okhor-app --help      # --version / -V also work, no UI opens
```

`--help`/`--version` are handled before the UI opens, so the
binary is scriptable and smoke-testable without a terminal.

### Screenshot

The app is a terminal UI, so a screenshot is a terminal
capture: open it in your terminal, type `ami bangla`, and
capture the window (e.g. your terminal's screenshot shortcut,
or `script -qec "./okhor-app" /dev/null` recordings). There is
no bundled screenshot yet — the headless `tui.TestApp` tests
assert the rendered text (title, composition, candidates,
status line) instead of pixels.

## What it does

- **Live composition** — every keystroke recomputes the Bangla
  through the engine session API (`ami` → আমি, `bhalo` → ভালো).
- **Candidate bar** — up to 6 ranked candidates (dictionary +
  frequency + learned pairs). Press **1–6** or click a chip to
  commit one; the pick is learned.
- **Space / Enter commits and learns** the typed→committed
  pair into a user dictionary, persisted as TSV to
  `okhor-userdict.tsv` (override with `$OKHOR_USERDICT`) and
  reloaded on the next run. Learned pairs outrank built-ins.
- **Layouts** — Avro Phonetic, Probhat, National, Munir
  Optima, Avro Easy, Bornona. Click a layout chip or press
  **Ctrl+T** to cycle; the word being typed recomposes.
- **Output area** — committed Bangla accumulates below.
  **Ctrl+Y** (or the Copy/Export chip) writes it to
  `okhor-output.txt`.
- **Bijoy toggle** — **Ctrl+B** switches output/copy/export
  between Unicode and Bijoy (`unicode_to_bijoy`).
- **Theme** — dark by default (the author's standing
  preference); **Ctrl+G** toggles light/dark.
- **Editing** — Backspace deletes one grapheme cluster of the
  raw input (never half a conjunct/kar; with nothing being
  composed it eats the last output grapheme);
  **Ctrl+Backspace / Ctrl+W** deletes a whole word;
  **Ctrl+U** clears the word being composed. Paste works too.
- **Status line** — app + engine versions, the 213,849-word
  dictionary count, learned-pair count, active layout.

Keys: printable keys type · `Space`/`Enter` commit+learn ·
`1`–`6` pick · `Ctrl+T` layout · `Ctrl+B` Bijoy · `Ctrl+G`
theme · `Ctrl+Y` export · `Ctrl+C`/`Ctrl+Q`/`Esc` quit.
Mouse clicks work on candidate, layout and control chips.

## Why a terminal UI (pkg/tui, not pkg/ui)

`pkg/ui` — Blood's first-party native GPU windows — is the
preferred target for a desktop window, and the engine/UI
state logic here is front-end agnostic (`src/state.blood`
has no UI dependency, so a `pkg/ui` shell can reuse it).
On the Linux VPS where this was built and verified, `pkg/ui`
**builds but cannot run**: there is no `wgpu-native` v29
renderer installed, so a `ui` binary exits 2 immediately
(`built without the wgpu-native v29 renderer …`) for both
windowed and `--headless-render` runs, and there is no
display. Rather than ship an unverifiable window, the app
uses `pkg/tui`, which runs in any terminal, is testable
headless (`tui.TestApp`), and was verified end-to-end in a
real pty here (type → compose → commit → learn → export).
On a machine with wgpu-native v29 + a Vulkan driver + a
display, a `pkg/ui` front end over `src/state.blood` is the
natural next step; `pkg/ui`'s headless `FakeShell` tests
would exercise it in CI.

## Fonts (Bangla rendering)

The TUI sends Unicode text to your terminal; **your terminal
emulator's font must cover Bangla** (e.g. Noto Sans Bengali,
Hind Siliguri, Baloo Da 2 — usually installed by default on
Bangladeshi/Indian desktop installs). Without a Bengali
font you will see boxes/tofu even though the text bytes are
correct. Shaping/width: `pkg/tui` measures with
`ui.tokens` cluster widths, so conjuncts (ক্ষ, স্ত্র) stay
whole. For a future `pkg/ui` window, install a Bengali font
system-wide (Fontconfig on Linux, so HarfBuzz can find it).

## Clipboard

`pkg/ui.desktop` clipboard APIs cover **files and PNG
images only** (and return `Unsupported` on Linux) — there is
no text-clipboard call to use. `pkg/terminal` can encode an
OSC 52 clipboard write, but `tui.run`'s update closures
expose no output sink to queue one safely mid-frame. So
Copy here means **export to `okhor-output.txt`** (and the
status line says so); select-and-copy in your terminal also
works, as with any TUI. (If a future `pkg/tui` runtime
exposes an OSC 52 queue, Copy can write straight to the
terminal clipboard.)

## Files the app writes

- `$OKHOR_USERDICT` (default `./okhor-userdict.tsv`) —
  learned pairs, TSV `typed<TAB>bangla<TAB>count`, rewritten
  after each newly learned pair, loaded at startup.
- `./okhor-output.txt` — on Copy/Export only.

Both are per-working-directory; run the app from a directory
you don't mind them in.

## Development

```sh
blood check .    # typecheck (toolchain 0.0.27)
blood lint .     # 0 findings
blood test .     # state logic + headless TUI draw/key tests
```

- `src/state.blood` — pure app logic over the engine
  session/userdict APIs (no UI, unit-tested headless).
- `src/main.blood` — the `pkg/tui` front end: `draw`,
  `update`, `on_key`, `--help`/`--version`, persistence.

CI runs check/lint/test and a `--help` smoke test; the
interactive UI itself is not run in CI (no tty/GPU there) —
the `TestApp` tests cover draw and key handling instead.

## Honest limits (v0.1.0)

- Terminal UI, not a native window or an OS IME: it does not
  type into other apps yet (the engine's session API is the
  IME-shaped part; an IBus/TSF shell is future work).
- Number keys 1–6 pick candidates while composing, so a word
  cannot *start* with those digits (the usual IME trade-off).
- Tab moves keyboard focus between controls (tui default);
  typing targets the input box, which starts focused —
  click it (or restart) if focus has moved to a chip.
  Mouse clicks on chips work regardless.
- No layout-file import in the app yet (the engine supports
  it; the app exposes the 5 fixed layouts + Phonetic).
- Output area shows the whole committed text; very long
  pastes scroll off the top of the terminal pane.

## License

MIT for the app code (see `LICENSE`). The Okhor engine is a
fetched dependency with its own licenses for code and data
(upodesh MIT, Google lexicon CC BY 4.0, bn_50k-derived
frequency tiers CC BY-SA 4.0, poriborton Bijoy table MIT) —
see `NOTICE` and the engine's own NOTICE/data READMEs.
