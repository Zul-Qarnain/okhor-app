# Okhor GUI (Linux, Qt6)

The headline desktop app: `okhor-gui` — system tray icon (অ),
settings window, candidate popup and optional top bar, like
Avro Keyboard / OpenBangla Keyboard. The keyboard itself
works in every app through the IBus engine; this window is
its control centre. (The terminal program is now only a
demo: okhor-terminal (demo).)

## Build & run

```sh
blood pkg fetch
blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/libokhor.so
cmake -S gui -B build-gui            # needs qt6-base-dev + cmake
cmake --build build-gui
./build-gui/okhor-gui                # settings window (typing test inside)
./build-gui/okhor-gui --tray         # start hidden in the tray
QT_QPA_PLATFORM=offscreen ./build-gui/okhor-gui --smoke-test   # CI check
```

The binary loads `libokhor.so` at runtime (dlopen): next to
the executable, in `engine/`, in the repo `bridge/` dir, at
`/usr/share/okhor`, or wherever `$OKHOR_BRIDGE` points. The
tarball/.deb installers place it correctly.

## What it does

- Tray menu: layout switch (Avro Phonetic + Probhat,
  National, Munir Optima, Avro Easy, Bornona), Bijoy output
  toggle, top-bar toggle, Settings, About, Quit. Closing the
  window hides to the tray.
- Settings window: layout picker, autocorrect (learn on
  commit), candidate count (1–9), dark/light theme (dark
  default), Bijoy output, typing test with live composition,
  clickable candidate buttons + popup under the field
  (digits 1–9 pick, Space commits), committed output with
  Copy, and the learned-dictionary viewer with Clear.
- Top bar: frameless always-on-top strip (draggable) showing
  layout + live composition, toggleable from the tray menu.
- Settings persist via QSettings (`okhor/okhor-gui`); learned
  words persist to `~/.local/share/okhor/userdict.tsv`
  (`$OKHOR_USERDICT` overrides), shared with the IBus engine.

Windows equivalent: `windows/src/okhor_tray.cpp`
(`okhor-tray.exe`). macOS: `macos/Sources/SettingsWindow.swift`
(menu-bar extra + Settings window in the IMK bundle).
