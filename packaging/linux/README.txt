Okhor (অক্ষর) — Bangla keyboard for Linux (IBus)
=================================================

Type English, read Bangla — in every app. Avro Phonetic by
default, plus Probhat, National, Munir Optima, Avro Easy and
Bornona layouts, ranked candidates, and a dictionary that
learns words you use.

INSTALL (no building needed)
----------------------------
1. Extract this tarball anywhere (e.g. your Downloads folder).
2. Open a terminal in the extracted folder and run:

       ./install.sh

3. ./install.sh already registers the keyboard for you: it
   writes the IBus component, adds ('ibus','okhor') to GNOME
   input sources, restarts IBus and verifies `ibus list-engine`.
   On non-GNOME desktops add it manually:
   - KDE / other: IBus settings > add "Okhor Bangla"
4. Switch to "Okhor Bangla" (Super+Space on GNOME) and type.

You need: IBus + python3 (with python3-gi) — both are
standard on GNOME/KDE desktops. If IBus is missing:
    sudo apt install ibus python3-gi

USING IT
--------
Type English letters in ANY app; Bangla appears as you type,
with a candidate popup at the cursor (your raw code shows as
preview text). Space/Enter commits and learns the selected
candidate, Arrows/Tab move the selection, keys 1-9 pick a
candidate, Backspace edits, Esc cancels. Change layout from
the IBus panel menu. The top bar shows অ while Okhor is the
active keyboard (Super+Space switches).

A Bengali font also helps (Noto Sans Bengali is usually
pre-installed): sudo apt install fonts-bengali

UNINSTALL
---------
    ./uninstall.sh       (removes the per-user copy)

ALTERNATIVE: .DEB PACKAGE
-------------------------
If you downloaded the .deb instead, install it with
    sudo apt install ./okhor-linux-x86_64-*.deb
It installs the same engine system-wide (/usr/share/okhor)
and registers the IBus component at /usr/share/ibus/component.
Then, as your user, run the one-command registration:
    sh /usr/share/okhor/register-ibus.sh
Remove it with: sudo apt remove okhor-app

SETTINGS WINDOW (secondary -- NOT the keyboard)
------------------------------------------------
Launch "Okhor Bangla Keyboard": the Blood pkg/ui window —
typing-test compose field with live candidates, layout
switcher, Bijoy toggle, theme (dark default), learned-
dictionary status. Typing in it types nowhere else; the
keyboard is the IBus engine above. There is no tray icon
for this window (pkg/ui has no tray API); quit with its
Quit button or Ctrl+Q. The top-bar অ indicator comes from
IBus/GNOME, not this window.

TERMINAL DEMO — okhor-terminal-demo (demo only)
-------------------------------------
./okhor-terminal-demo may also be bundled: a full-screen terminal typing
demo (great on servers / SSH). Run it and type.

Project: https://github.com/Zul-Qarnain/okhor-app
License: MIT (engine dependencies: see NOTICE in the repo)
