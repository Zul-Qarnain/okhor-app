# Okhor GUI — Blood `pkg/ui` desktop app (since v0.6.0; secondary settings window since v0.7.0)

The GUI is now written in Blood in [`../src/gui.blood`](../src/gui.blood)
(namespace `okhorapp.gui`, package entry `okhorapp.gui.main`), built on
Blood's first-party `pkg/ui`: native GPU windows (Wayland/X11 + wgpu/Vulkan
on Linux, D3D12 on Windows, Metal on macOS). It replaces the Qt6 Widgets
shell that shipped in v0.5.x (`gui/src/*.cpp`, CMake build) — those sources
are **removed** in v0.6.0; this directory now holds only the desktop-entry
and icon assets the packaging scripts stage next to the Blood binary.

```sh
blood pkg fetch
blood build okhorapp.gui.main -o okhor-gui
./okhor-gui --help      # exits before any window opens
./okhor-gui --version
```

Runtime needs (Linux): a Vulkan driver and the `wgpu-native` v29 shared
library (`libwgpu_native.so`). CI installs the official v29.0.1.1 release
to `/usr/local` and proves a real headless render (`--headless-render`);
see `.github/workflows/ci.yml`. Release tarballs/debs bundle
`lib/libwgpu_native.so` next to the binary (the binary's rpath also covers
`/usr/local/lib`). Without the renderer the binary still builds and
`--help`/`--version` work, but opening the window exits 2 with a clear
stderr line from `pkg/ui`.

Window contents: compose field with live Bangla composition and candidate
buttons, layout switcher (Avro Phonetic + five fixed layouts), Bijoy
toggle, dark/light theme (dark default), copy/export to
`okhor-output.txt`, clear input/output, committed-output pane, status
line. `pkg/ui` has no tray/status-item API (and no Linux screen-reader /
Wayland-IME support), so there is no tray icon or top-bar applet in
v0.6.0 — documented in the main README "Known limits". The terminal
program remains as `okhor-terminal-demo` (Blood `pkg/tui`, demo only).
