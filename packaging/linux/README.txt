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

3. Add the keyboard:
   - GNOME: Settings > Keyboard > Input Sources > + >
     Bangla > Okhor Bangla
   - KDE / other desktops: IBus settings > add "Okhor Bangla"
4. Switch to "Okhor Bangla" (Super+Space on GNOME) and type.

You need: IBus + python3 (with python3-gi) — both are
standard on GNOME/KDE desktops. If IBus is missing:
    sudo apt install ibus python3-gi

USING IT
--------
Type English letters; Bangla appears as you type, with a
candidate list. Space/Enter commits and learns the top
candidate, keys 1-9 pick a candidate, Backspace edits,
Esc cancels. Change layout from the IBus panel menu
(the small keyboard/triangle icon in your top bar).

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
Remove it with: sudo apt remove okhor-app

GUI APP (headline)
------------------
Launch "Okhor Bangla Keyboard": the Blood pkg/ui window —
compose field with live candidates, layout switcher, Bijoy
toggle, theme (dark default), learned-dictionary status.
There is no tray icon in v0.6.0 (pkg/ui has no tray API);
quit from the window's Quit button or Ctrl+Q.

TERMINAL DEMO — okhor-terminal-demo (demo only)
-------------------------------------
./okhor-terminal-demo may also be bundled: a full-screen terminal typing
demo (great on servers / SSH). Run it and type.

Project: https://github.com/Zul-Qarnain/okhor-app
License: MIT (engine dependencies: see NOTICE in the repo)
