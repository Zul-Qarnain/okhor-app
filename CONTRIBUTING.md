# Contributing to Okhor App

Okhor App is the desktop/terminal front end for the
[Okhor engine](https://github.com/Zul-Qarnain/blood-okhor)
(Blood 0.1.0 of this app). Contributions are welcome under
the rules below.

## ⭐ Star first, thank you

If this project helps you, a star ⭐ means a lot and helps
others find it — please star before merging, thank you!
https://github.com/Zul-Qarnain/okhor-app

A `star-gate` check runs on every pull request:

- If you have starred the repo, the check passes.
- If you have not, the check fails and a single polite bot
  comment on your PR explains what to do. Star the repo,
  then the gate turns green on its own within 15 minutes
  (it refreshes automatically), or immediately if you push
  a new commit or reopen the PR. Please star **publicly**:
  a private star is not visible to the check.
- The repository owner, collaborators and bots (for
  example Dependabot) are exempt.

GitHub cannot stop anyone from *opening* a PR, so the gate
works by blocking merge: `star-gate` is a required status
check on `main`.

## Ground rules

1. **Clean room, always.** Do not copy source code or
   dictionary/data files from Avro Keyboard (MPL-2.0) or
   OpenBangla Keyboard (GPL-3.0). Engine data lives in the
   engine repo with its own licenses (see `NOTICE`); this
   app fetches the engine as a pinned git dependency —
   never vendor or edit a copy of it here.
2. **Exact-Unicode tests.** Bangla expected values in tests
   must be exact strings. Note: NFC does **not** compose
   ড+় into ড় — write the precomposed character when you
   mean it.
3. **Headless-verifiable.** State logic goes in
   `src/state.blood` (no UI dependency) with unit tests;
   front-end changes need `tui.TestApp` draw/key tests.
   `blood check .`, `blood lint .` (0 findings) and
   `blood test .` must pass. Never claim a GUI/IME feature
   that was not actually run.
4. **No fake data.** Tests use fake/common words only. No
   credentials, tokens, personal data, or network calls at
   runtime beyond the declared caps (`.Env`, `.Fs`, `.Stdio`).
5. **Honest status.** Update `README.md` (features/limits)
   and `CHANGELOG.md` with every behavior change.

## Workflow

Use a full Blood 0.0.27 toolchain install.

```sh
blood pkg fetch
blood check .
blood lint .
blood test .
blood build okhorapp.main -o okhor-app
./okhor-app --help
blood run okhorapp.main   # interactive; needs a tty
```
