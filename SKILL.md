---
name: okhor-app
description: Build, test, run, or modify Okhor App (অক্ষর Okhor), the Blood Bangla typing app — pkg/ui GUI (src/gui.blood, headline) + pkg/tui terminal demo (src/main.blood) over the okhor engine: live composition, candidates, layout switching, learned user dictionary, Bijoy output. Use when working in the okhor-app repository.
---

# Okhor App (build/test/run notes)

package_name: okhor-app
entry: okhorapp.gui.main   # pkg/ui GUI; demo entry is okhorapp.main
toolchain: blood 0.0.27

build_check: blood check .
lint: blood lint .   # must stay 0 findings
test: blood test .   # state logic + headless gui FakeShell / tui.TestApp tests
build: blood build okhorapp.gui.main -o okhor-gui
demo_build: blood build okhorapp.main -o okhor-terminal-demo
run: ./okhor-gui            # pkg/ui window (needs wgpu-native v29 on Linux)
smoke_no_tty: ./okhor-gui --help ; ./okhor-gui --version ; xvfb-run -a ./okhor-gui --headless-render out.png --frames 2

notes:
  - Namespaces are okhorapp.* (NOT okhor.* — that prefix is
    owned by the engine dependency package "okhor").
  - Pure app logic lives in src/state.blood
    (namespace okhorapp.state) with no UI dependency:
    app_new/app_type/app_space/app_pick/app_backspace/
    app_backspace_word/app_set_layout/app_cycle_layout/
    app_toggle_bijoy/app_toggle_theme/app_candidates/
    app_composition/app_display_output/app_copy_text/
    app_import_userdict/app_export_userdict/app_status_line.
    Front ends (pkg/ui GUI in src/gui.blood — headline;
    pkg/tui demo in src/main.blood) are thin shells over
    these. app_sync_field is the GUI field-sync entry point
    (whole-text edits: suffix append or rebuild; trailing
    space commits, fresh trailing digit 1-6 picks).
  - Engine calls go through okhor.session_* /
    okhor.userdict_* / okhor.unicode_to_bijoy /
    okhor.dictionary_count / okhor.version. The engine is
    pinned by git dep to Zul-Qarnain/blood-okhor v0.5.1 in
    package.blood + package.lock; never edit the fetched
    copy (regenerate/fetch instead).
  - Learned pairs persist as TSV via userdict_export to
    $OKHOR_USERDICT (default okhor-userdict.tsv in cwd);
    load at startup, persist after a learn (learn_dirty).
  - pkg/ui GUI needs wgpu-native v29 headers/lib in a system
    path (/usr/local — Blood's sandbox refuses BLOOD_CC -I
    outside a package root) + Vulkan; without it the binary
    builds, --help/--version work, window open exits 2.
    Scene capacity: use ui.Scene.open(512,...) +
    Window.run_with, NOT ui.run's default 64-node scene.
    pkg/ui has NO tray/status-item API (window only).
  - Bangla font requirement is the host's (terminal for the
    demo; fontconfig/HarfBuzz fallback for pkg/ui — a
    DejaVu-only default renders tofu). The app sends
    Unicode text only.
  - CI (GitHub) runs pkg fetch/check/lint/test + GUI/demo
    builds + --help/--version + a real headless GUI render
    (wgpu + lavapipe + Xvfb). Interactive windows are never
    clicked through in CI; FakeShell/TestApp tests cover
    draw/on/keys headless.
