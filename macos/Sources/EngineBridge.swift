import Foundation

/// Dynamic loader for the Blood-built libokhor bridge
/// (bridge/okhor_abi.h). Symbol resolution is by dlsym so the
/// input method bundle has no link-time dependency beyond
/// libokhor.dylib sitting in Contents/Frameworks (or
/// $OKHOR_DYLIB during development). If the library cannot be
/// loaded the controller passes keys through untouched.
final class EngineBridge {
    typealias SessionNew = @convention(c) (UnsafePointer<UInt8>?, Int) -> UInt64
    typealias FreeFn = @convention(c) (UInt64) -> Void
    typealias IntFn1 = @convention(c) (UInt64) -> Int32
    typealias FeedFn = @convention(c) (UInt64, UnsafePointer<UInt8>?, Int) -> Int32
    typealias TextFn = @convention(c) (UInt64, UnsafeMutablePointer<UInt8>?, Int) -> Int32
    typealias CommitFn = @convention(c) (UInt64, UInt64, UnsafeMutablePointer<UInt8>?, Int) -> Int32
    typealias CandFn = @convention(c) (UInt64, UInt64, UnsafeMutablePointer<UInt8>?, Int) -> Int32
    typealias StrArgFn = @convention(c) (UInt64, UnsafePointer<UInt8>?, Int) -> Int32
    typealias LearnFn = @convention(c) (UInt64, UnsafePointer<UInt8>?, Int, UnsafePointer<UInt8>?, Int) -> Int32

    private var dl: UnsafeMutableRawPointer?
    var handle: UInt64 = 0

    private(set) var sessionNew: SessionNew?
    private(set) var freeFn: FreeFn?
    private(set) var feed: FeedFn?
    private(set) var backspace: IntFn1?
    private(set) var reset: IntFn1?
    private(set) var commit: CommitFn?
    private(set) var inputFn: TextFn?
    private(set) var compositionFn: TextFn?
    private(set) var candCount: IntFn1?
    private(set) var cand: CandFn?
    private(set) var setLayout: StrArgFn?
    private(set) var learn: LearnFn?
    private(set) var exportFn: TextFn?
    private(set) var importFn: StrArgFn?

    var ok: Bool { handle != 0 }

    init() {
        var path = ProcessInfo.processInfo.environment["OKHOR_DYLIB"] ?? ""
        if path.isEmpty {
            path = Bundle.main.bundlePath + "/Contents/Frameworks/libokhor.dylib"
        }
        dl = dlopen(path, RTLD_NOW)
        if dl == nil { // dev fallback: next to the executable / cwd
            dl = dlopen("libokhor.dylib", RTLD_NOW)
        }
        guard let dl = dl else { return }
        func sym<T>(_ name: String, _ t: T.Type) -> T? {
            guard let s = dlsym(dl, name) else { return nil }
            return unsafeBitCast(s, to: T.self)
        }
        sessionNew = sym("okhor_session_new", SessionNew.self)
        freeFn = sym("okhor_free", FreeFn.self)
        feed = sym("okhor_feed", FeedFn.self)
        backspace = sym("okhor_backspace", IntFn1.self)
        reset = sym("okhor_reset", IntFn1.self)
        commit = sym("okhor_commit", CommitFn.self)
        inputFn = sym("okhor_input", TextFn.self)
        compositionFn = sym("okhor_composition", TextFn.self)
        candCount = sym("okhor_candidate_count", IntFn1.self)
        cand = sym("okhor_candidate", CandFn.self)
        setLayout = sym("okhor_set_layout", StrArgFn.self)
        learn = sym("okhor_learn", LearnFn.self)
        exportFn = sym("okhor_userdict_export", TextFn.self)
        importFn = sym("okhor_userdict_import", StrArgFn.self)
        if let enter = sym("blood_thread_enter", (@convention(c) () -> Int32).self) {
            _ = enter()
        }
        handle = withBytes("") { sessionNew?($0, 0) ?? 0 }
        loadUserdict()
    }

    deinit {
        if handle != 0 { freeFn?(handle) }
    }

    private func withBytes<T>(_ s: String, _ f: (UnsafePointer<UInt8>?) -> T) -> T {
        let bytes = [UInt8](s.utf8)
        return bytes.withUnsafeBufferPointer { f($0.baseAddress) }
    }

    private func callText(_ fn: TextFn?) -> String {
        guard let fn = fn, handle != 0 else { return "" }
        var buf = [UInt8](repeating: 0, count: 65536)
        let n = buf.withUnsafeMutableBufferPointer { fn(handle, $0.baseAddress, $0.count) }
        guard n > 0 else { return "" }
        return String(bytes: buf[..<Int(n)], encoding: .utf8) ?? ""
    }

    func inputText() -> String { callText(inputFn) }
    func composition() -> String { callText(compositionFn) }

    func candidates(limit: Int = 9) -> [String] {
        guard let candCount = candCount, let cand = cand, handle != 0 else { return [] }
        let count = candCount(handle)
        var out: [String] = []
        for i in 0..<min(Int(count), limit) {
            var buf = [UInt8](repeating: 0, count: 65536)
            let n = buf.withUnsafeMutableBufferPointer {
                cand(handle, UInt64(i), $0.baseAddress, $0.count)
            }
            if n <= 0 { break }
            if let s = String(bytes: buf[..<Int(n)], encoding: .utf8) { out.append(s) }
        }
        return out
    }

    @discardableResult
    func feedKey(_ ch: String) -> Bool {
        guard let feed = feed, handle != 0 else { return false }
        return withBytes(ch) { feed(handle, $0, ch.utf8.count) } == 0
    }

    func commitPick(_ index: Int) -> String {
        guard let commit = commit, handle != 0 else { return "" }
        var buf = [UInt8](repeating: 0, count: 65536)
        let n = buf.withUnsafeMutableBufferPointer {
            commit(handle, UInt64(index), $0.baseAddress, $0.count)
        }
        saveUserdict()
        guard n > 0 else { return "" }
        return String(bytes: buf[..<Int(n)], encoding: .utf8) ?? ""
    }

    func setLayoutByIndex(_ index: Int) {
        let ids = ["phonetic", "probhat", "national", "munir-optima", "avro-easy", "bornona"]
        guard index >= 0, index < ids.count, let setLayout = setLayout, handle != 0 else { return }
        let id = ids[index]
        _ = withBytes(id) { setLayout(handle, $0, id.utf8.count) }
    }

    // -- userdict persistence (~/.local/share/okhor/userdict.tsv
    //    shared with the Linux shell, else Application Support)
    private var userdictPath: URL {
        let base = FileManager.default.urls(for: .applicationSupportDirectory,
                                            in: .userDomainMask).first!
        return base.appendingPathComponent("Okhor/userdict.tsv")
    }

    private func loadUserdict() {
        guard let importFn = importFn, handle != 0 else { return }
        if let text = try? String(contentsOf: userdictPath, encoding: .utf8), !text.isEmpty {
            _ = withBytes(text) { importFn(handle, $0, text.utf8.count) }
        }
    }

    private func saveUserdict() {
        guard let exportFn = exportFn, handle != 0 else { return }
        let text = callText(exportFn)
        guard !text.isEmpty else { return }
        try? FileManager.default.createDirectory(
            at: userdictPath.deletingLastPathComponent(),
            withIntermediateDirectories: true)
        try? text.write(to: userdictPath, atomically: true, encoding: .utf8)
    }
}
