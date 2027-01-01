// Okhor GUI engine client: dlopen() wrapper around the
// libokhor C ABI (bridge/okhor_abi.h), the same bridge the
// IBus, TSF and InputMethodKit shells drive. Loading at
// runtime (instead of link time) lets one okhor-gui binary
// work from a build tree, a tarball install (~/.local/share/
// okhor/engine) and a system .deb (/usr/share/okhor) alike:
// the library is searched next to the executable first.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <functional>

class EngineClient : public QObject {
    Q_OBJECT
public:
    explicit EngineClient(QObject *parent = nullptr);
    ~EngineClient() override;

    // Load libokhor and open a session in `layoutId`.
    // Returns false (ok() stays false) when no library is
    // found; error() then says where it looked.
    bool start(const QString &layoutId);
    bool ok() const { return m_handle != 0; }
    bool hasBijoy() const { return m_toBijoy != nullptr; }
    QString error() const { return m_error; }
    QString libraryPath() const { return m_libPath; }

    void setLayout(const QString &layoutId);
    void feedText(const QString &text);
    void backspace();
    void backspaceWord();
    void reset();

    QString input() const;
    QString composition() const;
    QStringList candidates(int limit) const;
    // Commit candidate `index` (0 = top). Returns the text
    // to insert (just the committed word, no trailing
    // space — the caller adds one, like every other shell).
    QString commit(int index, bool learn);

    QString userdictExport() const;
    void userdictImport(const QString &tsv);
    // Unicode Bangla -> Bijoy legacy bytes. Returns the
    // input unchanged when the loaded bridge predates the
    // okhor_unicode_to_bijoy export.
    QString toBijoy(const QString &unicode) const;

    static const QStringList &layoutIds();
    static const QStringList &layoutLabels();

private:
    using SessionNewFn = uint64_t (*)(const uint8_t *, size_t);
    using FreeFn = void (*)(uint64_t);
    using IntFn = int32_t (*)(uint64_t);
    using FeedFn = int32_t (*)(uint64_t, const uint8_t *, size_t);
    using TextFn = int32_t (*)(uint64_t, uint8_t *, size_t);
    using CommitFn = int32_t (*)(uint64_t, uint64_t, uint8_t *, size_t);
    using CandFn = int32_t (*)(uint64_t, uint64_t, uint8_t *, size_t);
    using StrArgFn = int32_t (*)(uint64_t, const uint8_t *, size_t);
    using LearnFn = int32_t (*)(uint64_t, const uint8_t *, size_t,
                                 const uint8_t *, size_t);
    using BijoyFn = int32_t (*)(const uint8_t *, size_t, uint8_t *, size_t);

    QString readText(const std::function<int32_t(uint8_t *, size_t)> &call) const;
    int32_t callStrArg(const StrArgFn fn, const QString &s) const;

    void *m_lib = nullptr;
    uint64_t m_handle = 0;
    QString m_libPath;
    QString m_error;

    SessionNewFn m_sessionNew = nullptr;
    FreeFn m_free = nullptr;
    FeedFn m_feed = nullptr;
    IntFn m_backspace = nullptr;
    IntFn m_backspaceWord = nullptr;
    IntFn m_reset = nullptr;
    TextFn m_input = nullptr;
    TextFn m_composition = nullptr;
    IntFn m_candCount = nullptr;
    CandFn m_cand = nullptr;
    CommitFn m_commit = nullptr;
    StrArgFn m_setLayout = nullptr;
    LearnFn m_learn = nullptr;
    TextFn m_export = nullptr;
    StrArgFn m_import = nullptr;
    BijoyFn m_toBijoy = nullptr;
};
