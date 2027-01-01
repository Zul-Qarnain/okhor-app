import SwiftUI

/// Containing app for the Okhor keyboard extension.
/// iOS requires a host app for a custom keyboard; this one
/// only explains how to enable it (the real UI is the
/// extension's `KeyboardViewController`).
@main
struct OkhorApp: App {
    var body: some Scene {
        WindowGroup { ContentView() }
    }
}

struct ContentView: View {
    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 16) {
                Text("অক্ষর Okhor").font(.largeTitle).bold()
                Text("A Bangla keyboard: type English (Avro Phonetic), read Bangla in every app.")
                Text("Enable it:")
                    .font(.headline)
                Text("1. Open Settings → General → Keyboard → Keyboards → Add New Keyboard… → Okhor.\n\n2. Tap Okhor and keep “Allow Full Access” OFF — Okhor is fully on-device and needs no network access.\n\n3. Switch keyboards with the 🌐 globe key, type `ami` → আমি, tap a candidate or press Space to commit.")
                Text("Source build (no published IPA yet): a distributable build needs a paid Apple Developer Program membership for signing — see the ios/README.md in the repository. This screen changes nothing on the system by itself.")
                    .font(.footnote).foregroundStyle(.secondary)
            }
            .padding()
            .frame(maxWidth: .infinity, alignment: .leading)
        }
    }
}
