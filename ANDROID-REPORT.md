# Okhor Android keyboard report

## Shape

- `android/` is a standalone Gradle Android project: Kotlin, platform
  `InputMethodService`, platform widgets, no AndroidX runtime dependency.
- App ID `com.okhor.android`; version `0.2.1`; min SDK 28 (Android 9),
  target/compile SDK 34; `arm64-v8a` only.
- Dark theme is the default. The view has QWERTY keys, a composition/status
  row, a horizontal candidate bar, Space, Enter, Backspace, and Layout.
- `OkhorInputMethodService` uses `InputConnection` preedit and commit APIs.
  Cursor positions are computed as UTF-16 `length + 1` (the API is 1-based).
- Backspace edits the engine's raw input while composing. Otherwise it uses
  `BreakIterator` and deletes the last grapheme's UTF-16 length, not one byte
  or one surrogate half.

## Native engine path

- Blood 0.0.27 documents `android-arm64` as
  `aarch64-unknown-linux-android28`, with `cdylib` output and NDK API 28+.
  No staticlib is needed.
- CI builds `libokhor.so` with:

  ```sh
  blood build . --target android-arm64 --emit cdylib \
    --emit-header bridge/okhor_abi.h \
    -o android/app/src/main/jniLibs/arm64-v8a/libokhor.so
  ```

- `okhor_jni.cpp` builds `libokhor_jni.so`. It dynamically loads
  `libokhor.so`, resolves the functions in `bridge/okhor_abi.h`, checks ABI
  version 1, and registers the Blood thread for the IME thread. It also
  balances thread cleanup and retries output buffers using the ABI's
  required-length return value.
- JNI UTF-8/UTF-16 conversion handles Bangla and surrogate pairs. Kotlin
  owns the session handle and persists the exported TSV after commit/learn.
- The dictionary file is private app storage:
  `filesDir/userdict.tsv`. Writes use a temporary-file replace with a
  direct-write fallback; storage errors do not crash the IME.

## Keys and layouts

- Phonetic mode feeds letters to Blood and shows live composition plus up
  to nine candidates. Candidate tap, Space, and Enter commit/learn the
  selected/top candidate. Candidate and Space commits add a space; Enter
  then sends the normal Enter key.
- Layout switches between `Avro Phonetic` and `Fixed QWERTY`.
  **Fixed means literal ASCII QWERTY output**, not one of the engine's five
  fixed Bangla layouts. This is an explicit shell assumption; switching
  clears the current preedit.
- The fallback is labelled `Kotlin fallback` in the status row when the
  native library or JNI wrapper cannot be loaded.

## Fallback limit

`AvroTransliterator.kt` is original, small, rule-based Kotlin code. It is
only a fallback, not a port of the full Blood engine or its dictionary.
It covers basic vowels, consonants, common digraphs, clusters, and learned
pairs. It is not expected to match every Avro word or candidate ranking.

TODO: replace it with a complete clean-room Avro port if a native ARM64
library cannot be supplied. The native JNI path is preferred and is the
path exercised by the Android CI build when `libokhor.so` is present.

## Verification

Executed here:

- Pure sandbox Unicode checks passed for `ami -> আমি`,
  `bhalo -> ভালো`, and `bangla -> বাংলা`.
- A read-only independent review checked the Kotlin/JNI/Gradle/workflow
  code. Cursor positioning, ABI version checking, release signing, tag
  interpolation, and artifact failure handling were reviewed and fixed.

Not executed here:

- Shell command execution was denied by the environment approval callback
  for both the ordinary command tool and the background-process tool.
  Therefore no local Java/Kotlin/Gradle/Blood/Android SDK/ADB result was
  obtained.
- No Gradle compilation, JVM test run, Blood ARM64 build, APK assembly,
  emulator/device run, or GitHub Actions run was performed locally.
- No Git commit was created. The checkout was already on
  `android-keyboard`; the requested `git commit` could not be run because
  shell execution was denied. No push was attempted.

The JVM tests in `android/app/src/test` are ready for
`gradle -p android testDebugUnitTest`; they have not run in this environment.

## CI and release

- `.github/workflows/ci.yml` adds an `android` job: Ubuntu, JDK 17,
  Android SDK 34, NDK 27.0.12077973, CMake 3.22.1, Blood 0.0.27,
  `testDebugUnitTest assembleDebug`, and APK artifact upload.
- `.github/workflows/release.yml` adds the ARM64 Blood build and a signed
  release APK asset. Existing Linux/Windows/macOS jobs are retained.
- Android release signing requires these repository secrets:
  `OKHOR_KEYSTORE_BASE64`, `OKHOR_STORE_PASSWORD`, `OKHOR_KEY_ALIAS`, and
  `OKHOR_KEY_PASSWORD`. The keystore must be base64-encoded. No key or
  password is committed. Without them the Android release job fails;
  the aggregate release still packages the existing platform assets when
  those three jobs succeed.
- Artifact uploads use `if-no-files-found: error`. Tag names are passed to
  the packaging shell through `TAG_NAME`, not interpolated into shell code.

## Install from source

Prerequisites: JDK 17, Gradle 8.7, Android SDK 34, NDK
27.0.12077973, CMake 3.22.1, and Blood 0.0.27. Android 9+ ARM64 device or
emulator required.

```sh
blood pkg fetch
mkdir -p android/app/src/main/jniLibs/arm64-v8a
blood build . --target android-arm64 --emit cdylib \
  --emit-header bridge/okhor_abi.h \
  -o android/app/src/main/jniLibs/arm64-v8a/libokhor.so
gradle -p android testDebugUnitTest assembleDebug
adb install -r android/app/build/outputs/apk/debug/app-debug.apk
```

Then open Android Settings, find **Languages & input / On-screen keyboard**
(the wording varies by Android version), enable **Okhor Bangla**, and select
it as the current keyboard. The app has no launcher activity; it is an IME
service only.

For a local release build, set `OKHOR_KEYSTORE`, `OKHOR_STORE_PASSWORD`,
`OKHOR_KEY_ALIAS`, and `OKHOR_KEY_PASSWORD` to a stable signing keystore,
then run `gradle -p android assembleRelease`. The CI release asset uses the
repository secrets described above.

## Remaining limits

- ARM64 only; no x86 emulator ABI is configured.
- No on-device validation has been performed here.
- The Kotlin fallback is intentionally incomplete; use the Blood/JNI APK
  for full Okhor composition and candidates.
- Fixed mode is literal ASCII, not a fixed Bangla keyboard layout.
- On-screen QWERTY is implemented; physical-keyboard key handling is not a
  separate tested path.
- MIT applies to the original Android shell code. Blood and the Okhor
  engine retain their own dependency licenses; see `NOTICE` and `LICENSE`.
