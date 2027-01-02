Okhor (অক্ষর) — Bangla keyboard for Windows
===========================================

Type English, read Bangla — in every app. Avro Phonetic by
default, plus Probhat, National, Munir Optima, Avro Easy and
Bornona layouts, ranked candidates, and a dictionary that
learns words you use.

INSTALL (no building needed)
----------------------------
1. Extract this zip anywhere (e.g. your Downloads folder).
   Keep okhor-tip.dll and okhor-bridge.dll together.
2. Open "Command Prompt" as Administrator:
   Start menu > type "cmd" > right-click > Run as administrator.
3. In that window, go to the extracted folder, e.g.:

       cd %USERPROFILE%\Downloads\okhor-windows-x86_64-v0.7.0
       register-okhor.cmd

   This copies both DLLs to %ProgramFiles%\Okhor and
   registers the keyboard.
4. Add the keyboard:
   Settings > Time & language > Language & region >
   Add a language > Bangla > (options) — then add
   "Okhor Bangla" under Keyboards, or use the language
   bar in the taskbar / press Win+Space to switch to it.
5. Click any text box and type English. Bangla appears
   as you type.

If Windows SmartScreen or antivirus warns about the DLLs:
they are unsigned binaries from the open-source project
(source on GitHub). Choose "More info" > "Run anyway"
only if you trust the download source.

GUI APP (headline)
------------------
okhor-gui.exe is the Blood pkg/ui settings window (secondary since v0.7.0; the old
C++ tray app is removed — pkg/ui has no tray API yet): compose
field, live composition + candidates, layout menu (Avro Phonetic + five fixed
layouts), Bijoy toggle, Settings and Quit. Double-click for
the Settings window with a live typing test. Keep it next to
okhor-bridge.dll. It is optional — the keyboard works
without it — but it is the friendly face of Okhor.

USING IT
--------
Type English letters; Bangla appears as you type, with a
candidate list. Space/Enter commits and learns the top
candidate, keys 1-9 pick a candidate, Backspace edits,
Esc cancels. Ctrl+Alt+T cycles the layout (Avro Phonetic,
Probhat, National, Munir Optima, Avro Easy, Bornona).

A Bengali font helps (Noto Sans Bengali / Hind Siliguri /
Baloo Da 2 — install one if you see boxes/tofu).

UNINSTALL
---------
In an elevated Command Prompt in the extracted folder:

       unregister-okhor.cmd

Project: https://github.com/Zul-Qarnain/okhor-app
License: MIT (engine dependencies: see NOTICE in the repo)
