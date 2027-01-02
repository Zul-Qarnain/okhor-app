Okhor (অক্ষর) — Bangla keyboard for macOS
=========================================

Type English, read Bangla — in every app. Avro Phonetic by
default, plus Probhat, National, Munir Optima, Avro Easy and
Bornona layouts, ranked candidates, and a dictionary that
learns words you use.

INSTALL (no building needed)
----------------------------
1. Extract this zip. You get OkhorInputMethod.app,
   install.sh / uninstall.sh and this README.
2. Open Terminal in the extracted folder and run:

       sh install.sh

   (This copies the input method to
   ~/Library/Input Methods.)
3. Add the keyboard:
   System Settings > Keyboard > Input Sources > + >
   Bangla > Okhor Bangla
   If it does not appear, log out and back in, then look again.
4. Click any text box and type English. Bangla appears
   as you type; candidates show in the candidate window.

Note: this build is ad-hoc signed (not notarized), so a
fresh download may need Gatekeeper approval:
System Settings > Privacy & Security > "Allow anyway"
for OkhorInputMethod if prompted. Source is on GitHub.

GUI APP (headline)
------------------
The bundle is a minimal IMK shim (layout menu on the input
method). The settings GUI is the bundled `okhor-gui` Blood
pkg/ui binary (v0.7.0; no menu-bar extra — pkg/ui has none):
layout switch (Avro Phonetic + five fixed layouts),
Settings... and Quit. The Settings window has the usual
controls plus a typing test with live candidates. If a
macOS version hides the menu-bar item for this background
input method, the same menu appears while Okhor is the
active keyboard (input menu in the menu bar).

USING IT
--------
Type English letters; Bangla appears as you type.
Space/Enter commits and learns the top candidate, keys
1-9 pick a candidate, Backspace edits, Esc cancels.
Ctrl+Option+T cycles the layout (Avro Phonetic, Probhat,
National, Munir Optima, Avro Easy, Bornona).

A Bengali font helps (Noto Sans Bengali / Hind Siliguri
are usually present; install one if you see boxes/tofu).

UNINSTALL
---------
    sh uninstall.sh

Project: https://github.com/Zul-Qarnain/okhor-app
License: MIT (engine dependencies: see NOTICE in the repo)
