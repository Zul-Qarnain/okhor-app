// Okhor GUI engine client implementation (dlopen of the
// libokhor bridge; see engine_client.h for why).
#include "engine_client.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#include <dlfcn.h>
#include <vector>

namespace {

const char *kLibNames[] = {"libokhor.so", "libokhor.dylib"};

QStringList librarySearchPaths() {
    QStringList paths;
    const QString env = qEnvironmentVariable("OKHOR_BRIDGE");
    if (!env.isEmpty())
        paths << env;

    const QString exeDir =
        QDir(QCoreApplication::applicationDirPath()).absolutePath();
    // Installed layouts: exe next to the library, exe in a
    // bin/ dir with the library in ../share/okhor, .deb
    // (/usr/share/okhor/okhor-gui + libokhor.so alongside),
    // tarball (~/.local/share/okhor/okhor-gui + engine/).
    const QStringList dirs = {
        exeDir,
        exeDir + QStringLiteral("/engine"),
        exeDir + QStringLiteral("/../engine"),
        exeDir + QStringLiteral("/../../bridge"),  // build tree gui/ -> repo root
        exeDir + QStringLiteral("/../bridge"),
        QDir::currentPath() + QStringLiteral("/bridge"),
        QDir::currentPath(),
        QStringLiteral("/usr/share/okhor"),
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
            QStringLiteral("/okhor"),
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
            QStringLiteral("/okhor/engine"),
    };
    for (const QString &d : dirs) {
        for (const char *name : kLibNames)
            paths << d + QLatin1Char('/') + QLatin1String(name);
    }
    paths << QStringLiteral("libokhor.so");
    return paths;
}

template <typename T>
T sym(void *lib, const char *name) {
    void *p = dlsym(lib, name);
    return p ? reinterpret_cast<T>(p) : nullptr;
}

QByteArray utf8(const QString &s) { return s.toUtf8(); }

} // namespace

const QStringList &EngineClient::layoutIds() {
    static const QStringList ids = {"phonetic", "probhat", "national",
                                    "munir-optima", "avro-easy", "bornona"};
    return ids;
}

const QStringList &EngineClient::layoutLabels() {
    static const QStringList labels = {
        QStringLiteral("Avro Phonetic"), QStringLiteral("Probhat"),
        QStringLiteral("National"),     QStringLiteral("Munir Optima"),
        QStringLiteral("Avro Easy"),    QStringLiteral("Bornona")};
    return labels;
}

EngineClient::EngineClient(QObject *parent) : QObject(parent) {}

EngineClient::~EngineClient() {
    if (m_handle != 0 && m_free)
        m_free(m_handle);
    if (m_lib)
        dlclose(m_lib);
}

bool EngineClient::start(const QString &layoutId) {
    const QStringList paths = librarySearchPaths();
    for (const QString &p : paths) {
        m_lib = dlopen(p.toUtf8().constData(), RTLD_NOW | RTLD_LOCAL);
        if (m_lib) {
            m_libPath = p;
            break;
        }
    }
    if (!m_lib) {
        m_error = QStringLiteral(
                      "libokhor.so not found. Looked in: %1. "
                      "Set OKHOR_BRIDGE to its path, or run "
                      "./install.sh from the Okhor tarball first.")
                      .arg(paths.mid(0, 6).join(QStringLiteral(", ")));
        return false;
    }

    m_sessionNew = sym<SessionNewFn>(m_lib, "okhor_session_new");
    m_free = sym<FreeFn>(m_lib, "okhor_free");
    m_feed = sym<FeedFn>(m_lib, "okhor_feed");
    m_backspace = sym<IntFn>(m_lib, "okhor_backspace");
    m_backspaceWord = sym<IntFn>(m_lib, "okhor_backspace_word");
    m_reset = sym<IntFn>(m_lib, "okhor_reset");
    m_input = sym<TextFn>(m_lib, "okhor_input");
    m_composition = sym<TextFn>(m_lib, "okhor_composition");
    m_candCount = sym<IntFn>(m_lib, "okhor_candidate_count");
    m_cand = sym<CandFn>(m_lib, "okhor_candidate");
    m_commit = sym<CommitFn>(m_lib, "okhor_commit");
    m_setLayout = sym<StrArgFn>(m_lib, "okhor_set_layout");
    m_learn = sym<LearnFn>(m_lib, "okhor_learn");
    m_export = sym<TextFn>(m_lib, "okhor_userdict_export");
    m_import = sym<StrArgFn>(m_lib, "okhor_userdict_import");
    m_toBijoy = sym<BijoyFn>(m_lib, "okhor_unicode_to_bijoy");

    if (!m_sessionNew || !m_feed || !m_commit || !m_composition) {
        m_error = QStringLiteral(
                      "libokhor at %1 does not export the session ABI "
                      "(okhor_session_new/feed/commit/composition).")
                      .arg(m_libPath);
        return false;
    }

    // Foreign-thread registration (same as the IBus/macOS
    // shells): the bridge adopts this thread's arena.
    if (auto enter = sym<int32_t (*)()>(m_lib, "blood_thread_enter"))
        enter();

    const QByteArray id = utf8(layoutId);
    m_handle = m_sessionNew(reinterpret_cast<const uint8_t *>(id.constData()),
                            static_cast<size_t>(id.size()));
    if (m_handle == 0) {
        m_error = QStringLiteral("okhor_session_new failed (layout %1).")
                      .arg(layoutId);
        return false;
    }
    return true;
}

int32_t EngineClient::callStrArg(const StrArgFn fn, const QString &s) const {
    if (!fn || m_handle == 0)
        return -1;
    const QByteArray b = utf8(s);
    return fn(m_handle, reinterpret_cast<const uint8_t *>(b.constData()),
              static_cast<size_t>(b.size()));
}

QString EngineClient::readText(
    const std::function<int32_t(uint8_t *, size_t)> &call) const {
    // ABI contract: returns the total byte length needed.
    std::vector<uint8_t> buf(65536);
    int32_t n = call(buf.data(), buf.size());
    if (n < 0)
        return QString();
    if (static_cast<size_t>(n) > buf.size()) {
        buf.assign(static_cast<size_t>(n), 0);
        n = call(buf.data(), buf.size());
        if (n < 0)
            return QString();
    }
    const size_t len = static_cast<size_t>(
        qMin<int64_t>(n, static_cast<int64_t>(buf.size())));
    return QString::fromUtf8(reinterpret_cast<const char *>(buf.data()),
                             static_cast<qsizetype>(len));
}

void EngineClient::setLayout(const QString &layoutId) {
    callStrArg(m_setLayout, layoutId);
}

void EngineClient::feedText(const QString &text) {
    callStrArg(m_feed, text);
}

void EngineClient::backspace() {
    if (m_backspace && m_handle)
        m_backspace(m_handle);
}

void EngineClient::backspaceWord() {
    if (m_backspaceWord && m_handle)
        m_backspaceWord(m_handle);
}

void EngineClient::reset() {
    if (m_reset && m_handle)
        m_reset(m_handle);
}

QString EngineClient::input() const {
    if (!m_input || m_handle == 0)
        return QString();
    return readText([this](uint8_t *p, size_t n) { return m_input(m_handle, p, n); });
}

QString EngineClient::composition() const {
    if (!m_composition || m_handle == 0)
        return QString();
    return readText(
        [this](uint8_t *p, size_t n) { return m_composition(m_handle, p, n); });
}

QStringList EngineClient::candidates(int limit) const {
    QStringList out;
    if (!m_candCount || !m_cand || m_handle == 0)
        return out;
    const int32_t count = m_candCount(m_handle);
    if (count <= 0)
        return out;
    const int upto = qMin<int>(count, qMax(1, limit));
    for (int i = 0; i < upto; ++i) {
        const QString c = readText([this, i](uint8_t *p, size_t n) {
            return m_cand(m_handle, static_cast<uint64_t>(i), p, n);
        });
        if (!c.isEmpty())
            out << c;
    }
    return out;
}

QString EngineClient::commit(int index, bool learn) {
    if (!m_commit || m_handle == 0)
        return QString();
    // The ABI commit always learns the pair. When the user
    // turned autocorrect/learn off, snapshot the dictionary
    // and restore it afterwards so the choice is not learned.
    const QString before = learn ? QString() : userdictExport();
    const QString committed = readText([this, index](uint8_t *p, size_t n) {
        return m_commit(m_handle, static_cast<uint64_t>(qMax(0, index)), p, n);
    });
    if (!learn && m_export)
        userdictImport(before);
    return committed;
}

QString EngineClient::userdictExport() const {
    if (!m_export || m_handle == 0)
        return QString();
    return readText([this](uint8_t *p, size_t n) { return m_export(m_handle, p, n); });
}

void EngineClient::userdictImport(const QString &tsv) {
    callStrArg(m_import, tsv);
}

QString EngineClient::toBijoy(const QString &unicode) const {
    if (!m_toBijoy)
        return unicode;
    const QByteArray b = utf8(unicode);
    std::vector<uint8_t> buf(65536);
    auto call = [this, &b](uint8_t *p, size_t n) {
        return m_toBijoy(reinterpret_cast<const uint8_t *>(b.constData()),
                          static_cast<size_t>(b.size()), p, n);
    };
    int32_t n = call(buf.data(), buf.size());
    if (n < 0)
        return unicode;
    if (static_cast<size_t>(n) > buf.size()) {
        buf.assign(static_cast<size_t>(n), 0);
        n = call(buf.data(), buf.size());
        if (n < 0)
            return unicode;
    }
    const size_t len = static_cast<size_t>(
        qMin<int64_t>(n, static_cast<int64_t>(buf.size())));
    return QString::fromUtf8(reinterpret_cast<const char *>(buf.data()),
                             static_cast<qsizetype>(len));
}
