---
name: okhor-app
description: Build, test, run, or modify Okhor App (অক্ষর Okhor), the Blood Bangla typing app on pkg/tui over the okhor engine — live composition, candidates, layout switching, learned user dictionary, Bijoy output. Use when working in the okhor-app repository.
---

# Okhor App (build/test/run notes)

package_name: okhor-app
entry: okhorapp.main
toolchain: blood 0.0.27

build_check: blood check .
lint: blood lint .   # must stay 0 findings
test: blood test .   # state logic + headless tui.TestApp tests
build: blood build okhorapp.main -o okhor-app
run: blood run okhorapp.main   # needs a tty; or ./okhor-app
smoke_no_tty: ./okhor-app --help ; ./okhor-app --version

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
    Front ends (current: pkg/tui in src/main.blood) are thin
    shells over these.
  - Engine calls go through okhor.session_* /
    okhor.userdict_* / okhor.unicode_to_bijoy /
    okhor.dictionary_count / okhor.version. The engine is
    pinned by git dep to Zul-Qarnain/blood-okhor v0.5.0 in
    package.blood + package.lock; never edit the fetched
    copy (regenerate/fetch instead).
  - Learned pairs persist as TSV via userdict_export to
    $OKHOR_USERDICT (default okhor-userdict.tsv in cwd);
    load at startup, persist after a learn (learn_dirty).
  - pkg/ui (native windows) could NOT run on the build VPS
    (no wgpu-native v29; binaries exit 2) — see README
    "Why a terminal UI". A future pkg/ui shell should reuse
    src/state.blood unchanged and drive it from draw/on.
  - Bangla font requirement is the terminal's (Noto Sans
    Bengali etc.); the app sends Unicode text only.
  - CI (GitHub) runs pkg fetch/check/lint/test + binary
    --help smoke. The interactive TUI is never run in CI
    (no tty); tui.TestApp tests cover draw/keys headless.
