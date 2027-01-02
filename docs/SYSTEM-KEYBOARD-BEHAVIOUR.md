# Okhor system-keyboard behaviour spec

Written in v0.7.0 from OpenBangla Keyboard (OBK) and Avro Keyboard
behaviour. Sources studied: the OBK clone in the research tree
(`src/engine/ibus/main.cpp`, `src/frontend/TopBar.*`,
`src/shared/Settings.*`, `tools/install.sh`, README), Avro Keyboard
docs, and a live headless IBus 1.5.32 daemon on the test VPS
(Debian 13; no `openbangla-keyboard` package exists in Debian 13,
so OBK was not run — its engine source is the authoritative
protocol description and was followed key-for-key where noted).

## The product

Okhor is a **system keyboard**: select "Okhor Bangla" as the input
source once, then type English in *any* app (browser, editor, chat)
and Bangla is committed at the cursor. The Blood `pkg/ui` window
(`okhor-gui`) and the `pkg/tui` terminal program are secondary
settings/typing-test surfaces; typing in them types nowhere else.

## Activation

| Aspect | OpenBangla / Avro | Okhor (v0.7.0) |
|---|---|---|
| Linux switch | IBus trigger (GNOME default Super+Space cycles input sources; engine appears in GNOME top bar) | Same: `('ibus','okhor')` added to `org.gnome.desktop.input-sources` by `linux/register-ibus.sh`; Super+Space switches; GNOME top bar shows the engine icon `অ` (`linux/okhor.svg`, `<symbol>অ</symbol>` in the component) |
| Windows switch | — | TSF text service; Win+Space |
| macOS switch | — | InputMethodKit source; ⌃Space / menu |
| Android | — | IME service; keyboard switcher / globe key |
| iOS | — | Keyboard extension; globe key (source build, no IPA) |

## Typing behaviour (Linux IBus reference semantics)

OBK engine (`src/engine/ibus/main.cpp`) semantics, and Okhor's match:

1. **Feed**: printable keys feed the engine. Preedit = the
   *selected candidate* (underlined, at cursor), **auxiliary text =
   the raw typed code** (the "preview" under the cursor), and the
   lookup table (candidate window) shows ranked candidates,
   10/page, horizontal by default in OBK (`CandidateWinHorizontal`,
   range 0–9 labels). Okhor: identical — `EngineCore` returns
   `preedit` (selected candidate), `aux` (raw input), `candidates`,
   `selected`; the IBus shell builds a 10-page horizontal
   `IBus.LookupTable` with 1-based labels.
2. **Space / KP_Enter**: commit the selected candidate (and learn
   the pair), then *return False* so the app also receives the
   space. Okhor Linux: identical. (Windows TSF appends the space
   to the committed text; Android commits `text + " "` — same
   user-visible result.)
3. **Enter**: commit; OBK consumes it only if the
   `EnterKeyClosesPrevWin` setting is on (default off).
   Okhor: Enter commits and is consumed (no trailing newline) —
   **differs**, deliberately: a Bangla word followed by Enter in a
   chat/send field should send the word, not a blank line. Noted.
4. **Arrows / Tab**: while composing with a multi-candidate table,
   Left/Up = previous candidate, Right/Down/Tab = next (wrapping);
   preedit follows the selection. With no candidate table they
   commit and pass through. Okhor Linux: arrows/Tab move the
   selection (wrap) and update preedit; Tab with no candidates
   commits. Windows/macOS use the OS candidate UI selection
   instead of raw arrows — **differs in mechanism, same result**.
5. **Digits 1–9**: OBK/Avro do not use digits to pick (their users
   use arrows/Tab/click). Okhor additionally picks candidate *n*
   while composing (existing Okhor behaviour, kept) — **differs,
   additive**: a word still cannot *start* with 1–9.
6. **Backspace**: edit the raw input; if it becomes empty, hide
   preedit+table. Ctrl+Backspace deletes a word (Okhor; OBK Ctrl
   chords commit instead — see 8). Backspace with nothing
   composing passes through to the app (deletes app text).
7. **Escape**: cancel the word (clear raw input, hide UI).
8. **Ctrl/Alt chords**: OBK commits the word then passes the chord
   through. Okhor Linux: Ctrl/Alt (except Ctrl+Backspace) commits
   then returns False. **Match.** Key-release events are ignored.
9. **Focus out**: OBK finishes the session without committing.
   Okhor: identical (`core.reset()` + hide UI).
10. **Candidate click**: commits that candidate + learns.
    Okhor: identical via `candidate-selected`.
11. **Layout switching**: OBK via its TopBar window / settings
    (Avro Phonetic + Probhat, Munir Optima, National/Jatiya,
    Avro Easy, Bornona). Okhor: same six layouts, switched from
    the IBus panel engine property (cycles, label updates live,
    current typed input kept) — **differs in UI surface** (no
    standalone TopBar window; `pkg/ui` has no tray API, and the
    top-bar indicator is GNOME's IBus panel showing `অ`).
12. **Candidate window position**: IBus positions the lookup table
    at the cursor by the client/OS — same for OBK and Okhor.
    Okhor never owns a floating candidate window itself.

## Install / registration (one command per route)

- **Tarball**: `./install.sh` → copies engine to
  `~/.local/share/okhor`, writes `~/.local/share/ibus/component/okhor.xml`,
  runs `register-ibus.sh` (adds `('ibus','okhor')` to GNOME input
  sources, restarts IBus, verifies `ibus list-engine` shows okhor).
- **Source tree**: `linux/install-linux.sh` — same, plus builds
  `libokhor.so` with Blood when missing.
- **.deb**: system-wide component at `/usr/share/ibus/component`;
  per-user registration is `sh /usr/share/okhor/register-ibus.sh`
  (a root postinst cannot write the user's gsettings — stated
  plainly in the README/postinst).
- **Arch**: `/usr/share/ibus/component/okhor.xml` system-wide +
  `/usr/bin/okhor-register-ibus` one-command registration.
- **AppImage**: `./Okhor-x86_64.AppImage --install-ibus` (per-user,
  same helper; an AppImage cannot register a system component alone).

## Settings window contents (secondary)

`okhor-gui` (Blood `pkg/ui`): typing-test compose field, live
composition + candidate buttons, layout switcher (six layouts),
Bijoy toggle, dark/light theme, copy/export, clear input/output,
committed pane, status line. It shares the engine state logic
(`src/state.blood`) with the terminal demo but is **not** an input
method: no registration, no top-bar presence of its own.

## Honest differences summary

- No standalone OBK-style TopBar/layout-viewer windows (no tray API
  in `pkg/ui` 0.0.27; GNOME IBus panel + `অ` icon covers the
  indicator; layout property covers switching).
- Enter is consumed after commit (OBK default: not consumed).
- Digits 1–9 pick candidates (OBK: arrows/Tab/click only).
- No autocorrect-entry editor / layout-file loader (OBK has both);
  Okhor layouts are fixed built-ins and learning is commit-trained.
- Windows/macOS candidate selection uses the OS candidate UI
  rather than arrow-key movement of a custom table.
