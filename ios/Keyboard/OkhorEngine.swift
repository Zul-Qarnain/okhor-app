import Foundation

/// Engine seam for the iOS keyboard.
///
/// `NativeOkhorEngine` drives the real Okhor engine (Avro
/// Phonetic by default, six layouts) through the C ABI in
/// `bridge/okhor_abi.h`, statically linked from the Blood
/// `aarch64-apple-ios` / `aarch64-apple-ios-simulator`
/// staticlib (see `../build-bridge.sh`). Blood 0.0.27 does
/// support these targets (it refuses only when no iOS SDK is
/// present), so the native path is the shipped path.
///
/// Swap-in structure: if a future Blood release drops an iOS
/// target, replace `makeOkhorEngine()`'s return value with a
/// pure-Swift engine conforming to this protocol (same shape
/// as Android's `EngineFactory` / Kotlin fallback). The view
/// controller only ever talks to this protocol.
protocol OkhorEngine: AnyObject {
    var isNative: Bool { get }
    /// Raw typed input, live Bangla composition, ranked candidates.
    var snapshot: (input: String, composition: String, candidates: [String]) { get }
    func feed(_ text: String)
    func backspace()
    func reset()
    /// Commit candidate `index` (0 = top), learn it, return its text.
    func commit(index: Int) -> String
    func setLayout(_ id: String)
    func close()
}

func makeOkhorEngine() -> OkhorEngine {
    let engine = NativeOkhorEngine()
    if engine.isNative { return engine }
    // No native library / bad ABI: honest literal mode. Keys
    // type ASCII as-is; the status line says so. (Landing a
    // full Swift Avro port is future work — not faked here.)
    return LiteralEngine()
}

/// ASCII pass-through used only when the native engine cannot
/// start. Composition is always empty; Space commits input.
final class LiteralEngine: OkhorEngine {
    var isNative: Bool { false }
    private var raw = ""
    var snapshot: (input: String, composition: String, candidates: [String]) {
        (raw, "", [])
    }
    func feed(_ text: String) { raw += text }
    func backspace() { if !raw.isEmpty { raw.removeLast() } }
    func reset() { raw = "" }
    func commit(index: Int) -> String { let t = raw; raw = ""; return t }
    func setLayout(_ id: String) {}
    func close() {}
}

/// The real engine over the C ABI (`bridge/okhor_abi.h`).
/// Output calls return the required byte length (negative on
/// error), so buffers grow by retrying once at that size.
final class NativeOkhorEngine: OkhorEngine {
    var isNative: Bool { handle != 0 }
    private var handle: UInt64 = 0

    init() {
        // Foreign-thread registration for the Blood runtime,
        // and an ABI version check before trusting anything.
        guard okhor_abi_version() == 1, blood_thread_enter() == 0 else { return }
        handle = withBytes("phonetic") { okhor_session_new($0, 8) }
        if handle != 0, let saved = Self.loadUserdict() {
            _ = withBytes(saved) { okhor_userdict_import(handle, $0, saved.utf8.count) }
        }
    }

    deinit { close() }

    var snapshot: (input: String, composition: String, candidates: [String]) {
        guard handle != 0 else { return ("", "", []) }
        let count = Int(max(0, min(okhor_candidate_count(handle), 9)))
        var cands: [String] = []
        for i in 0..<count {
            let s = callText { okhor_candidate(handle, UInt64(i), $0, $1) }
            if !s.isEmpty { cands.append(s) }
        }
        return (callText { okhor_input(handle, $0, $1) },
                callText { okhor_composition(handle, $0, $1) },
                cands)
    }

    func feed(_ text: String) {
        guard handle != 0, !text.isEmpty else { return }
        _ = withBytes(text) { okhor_feed(handle, $0, text.utf8.count) }
    }

    func backspace() { if handle != 0 { _ = okhor_backspace(handle) } }
    func reset() { if handle != 0 { _ = okhor_reset(handle) } }

    func commit(index: Int) -> String {
        guard handle != 0 else { return "" }
        let text = callText { okhor_commit(handle, UInt64(index), $0, $1) }
        _ = okhor_reset(handle)
        Self.saveUserdict(callText { okhor_userdict_export(handle, $0, $1) })
        return text
    }

    func setLayout(_ id: String) {
        guard handle != 0 else { return }
        _ = withBytes(id) { okhor_set_layout(handle, $0, id.utf8.count) }
    }

    func close() {
        if handle != 0 { okhor_free(handle); handle = 0 }
    }

    // MARK: helpers

    private func withBytes<T>(_ s: String, _ f: (UnsafePointer<UInt8>?) -> T) -> T {
        let bytes = [UInt8](s.utf8)
        return bytes.withUnsafeBufferPointer { f($0.baseAddress) }
    }

    /// One ABI text-out call with required-length retry.
    private func callText(_ call: (UnsafeMutablePointer<UInt8>?, Int) -> Int32) -> String {
        var size = 4096
        for _ in 0..<2 {
            var buf = [UInt8](repeating: 0, count: size)
            let n = Int(buf.withUnsafeMutableBufferPointer { call($0.baseAddress, size) })
            if n < 0 { return "" }
            if n <= size {
                return String(bytes: buf[..<n], encoding: .utf8) ?? ""
            }
            size = n // buffer too small: ABI told us the required length
        }
        return ""
    }

    // Learned words persist the same TSV as the desktop
    // shells. NOTE: without an App Group entitlement (needs a
    // paid Apple Developer provisioning profile) the keyboard
    // extension cannot share storage with the containing app,
    // so this is the extension's own container and iOS may
    // purge it. See ../README.md.
    private static var userdictURL: URL {
        let base = FileManager.default.urls(for: .applicationSupportDirectory,
                                            in: .userDomainMask).first!
        return base.appendingPathComponent("Okhor/userdict.tsv")
    }

    private static func loadUserdict() -> String? {
        guard let text = try? String(contentsOf: userdictURL, encoding: .utf8),
              !text.isEmpty else { return nil }
        return text
    }

    private static func saveUserdict(_ text: String) {
        guard !text.isEmpty else { return }
        try? FileManager.default.createDirectory(
            at: userdictURL.deletingLastPathComponent(),
            withIntermediateDirectories: true)
        try? text.write(to: userdictURL, atomically: true, encoding: .utf8)
    }
}
