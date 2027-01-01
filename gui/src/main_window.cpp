// Okhor GUI main window + tray + top bar implementation.
#include "main_window.h"

#include "engine_client.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDir>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QScreen>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <QVBoxLayout>
#include <QFile>
#include <QFileInfo>

namespace {

const char *kVersion = "0.4.0";

// Dark-first stylesheet (Okhor brand green #0b3d2e accents).
const char *kDarkStyle = R"(
QMainWindow, QWidget { background: #17191c; color: #e8e8e8; }
QGroupBox { border: 1px solid #33383d; border-radius: 6px; margin-top: 10px; padding-top: 12px; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #9fd8c0; }
QLineEdit, QPlainTextEdit, QComboBox, QSpinBox {
    background: #202329; color: #e8e8e8; border: 1px solid #3a3f45;
    border-radius: 4px; padding: 4px; }
QPushButton { background: #24312b; color: #e8e8e8; border: 1px solid #3a3f45;
    border-radius: 4px; padding: 5px 12px; }
QPushButton:hover { background: #0b3d2e; }
QPushButton:checked { background: #0b3d2e; border-color: #2e9e77; }
QCheckBox { spacing: 6px; }
QLabel#compositionLabel { font-size: 20px; font-weight: bold; color: #ffd98a; }
QListWidget { background: #202329; color: #e8e8e8; border: 1px solid #3a3f45; }
QListWidget::item:selected { background: #0b3d2e; }
)";

const char *kLightStyle = R"(
QMainWindow, QWidget { background: #f4f5f4; color: #17201b; }
QGroupBox { border: 1px solid #c9d1cb; border-radius: 6px; margin-top: 10px; padding-top: 12px; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #0b3d2e; }
QLineEdit, QPlainTextEdit, QComboBox, QSpinBox {
    background: #ffffff; color: #17201b; border: 1px solid #b9c2bb;
    border-radius: 4px; padding: 4px; }
QPushButton { background: #e6efe9; color: #17201b; border: 1px solid #b9c2bb;
    border-radius: 4px; padding: 5px 12px; }
QPushButton:hover { background: #d3e7db; }
QPushButton:checked { background: #0b3d2e; color: #ffffff; }
QCheckBox { spacing: 6px; }
QLabel#compositionLabel { font-size: 20px; font-weight: bold; color: #8a5a00; }
QListWidget { background: #ffffff; color: #17201b; border: 1px solid #b9c2bb; }
QListWidget::item:selected { background: #0b3d2e; color: #ffffff; }
)";

} // namespace

// ---------------------------------------------------------------- TopBar

TopBar::TopBar(QWidget *parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint |
                          Qt::Tool) {
    setObjectName(QStringLiteral("topBar"));
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(10, 4, 10, 4);
    m_label = new QLabel(this);
    m_label->setStyleSheet(QStringLiteral(
        "background:#0b3d2e;color:#ffffff;font-weight:bold;padding:4px 8px;"
        "border-radius:6px;"));
    layout->addWidget(m_label, 1);

    auto *cycle = new QPushButton(QStringLiteral("↻ Layout"), this);
    connect(cycle, &QPushButton::clicked, this,
            &TopBar::cycleLayoutRequested);
    auto *settings = new QPushButton(QStringLiteral("Settings"), this);
    connect(settings, &QPushButton::clicked, this,
            &TopBar::settingsRequested);
    layout->addWidget(cycle);
    layout->addWidget(settings);
    setStyleSheet(QStringLiteral(
        "TopBar{background:#101214;border:1px solid #0b3d2e;"
        "border-radius:8px;}"));
}

void TopBar::setStatusText(const QString &layoutLabel,
                           const QString &composition) {
    m_label->setText(QStringLiteral("অ Okhor · %1 — %2")
                         .arg(layoutLabel,
                              composition.isEmpty()
                                  ? QStringLiteral("(empty)")
                                  : composition));
}

void TopBar::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton)
        m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
    QWidget::mousePressEvent(event);
}

void TopBar::mouseMoveEvent(QMouseEvent *event) {
    if (event->buttons() & Qt::LeftButton)
        move(event->globalPosition().toPoint() - m_dragOffset);
    QWidget::mouseMoveEvent(event);
}

// ---------------------------------------------------------------- MainWindow

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("অক্ষর Okhor — Bangla keyboard"));
    setWindowIcon(trayIcon());
    resize(640, 560);

    m_engine = new EngineClient(this);
    // Settings first, then the engine (layout comes from settings).
    loadSettings();

    const QStringList &ids = EngineClient::layoutIds();
    const QString initialId =
        (m_layoutIdx >= 0 && m_layoutIdx < ids.size()) ? ids[m_layoutIdx]
                                                      : ids.first();
    m_engineOk = m_engine->start(initialId);

    buildUi();
    buildTray();

    {
        QSettings s(QStringLiteral("okhor"), QStringLiteral("okhor-gui"));
        m_autocorrectCheck->setChecked(
            s.value(QStringLiteral("autocorrect"), true).toBool());
        m_candidateCountSpin->setValue(
            s.value(QStringLiteral("candidateCount"), 6).toInt());
        const bool dark = s.value(QStringLiteral("themeDark"), true).toBool();
        m_themeCombo->setCurrentIndex(dark ? 0 : 1);  // emits -> applies style
        applyThemeDark(dark);
        m_bijoyCheck->setChecked(s.value(QStringLiteral("bijoy"), false).toBool());
        m_topBarCheck->setChecked(
            s.value(QStringLiteral("topBar"), false).toBool());
        setLayoutIndex(m_layoutIdx, false);
    }

    if (!m_engineOk) {
        m_statusLabel->setText(
            QStringLiteral("Engine unavailable: %1").arg(m_engine->error()));
    } else {
        loadUserdictFile();
        m_statusLabel->setText(
            QStringLiteral("Okhor GUI %1 ready — engine: %2")
                .arg(QString::fromLatin1(kVersion), m_engine->libraryPath()));
    }
    refreshAfterEngineChange();
}

MainWindow::~MainWindow() = default;

QIcon MainWindow::trayIcon() const {
    // অ on the brand-green rounded square (same artwork as
    // linux/okhor.svg), painted so the tray shows it without
    // depending on an installed icon theme entry.
    QPixmap pix(64, 64);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(0x0b, 0x3d, 0x2e));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(2, 2, 60, 60, 12, 12);
    p.setPen(Qt::white);
    QFont f = font();
    f.setPixelSize(38);
    f.setBold(true);
    p.setFont(f);
    p.drawText(pix.rect(), Qt::AlignCenter, QStringLiteral("অ"));
    p.end();
    return QIcon(pix);
}

void MainWindow::buildUi() {
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(10);

    auto *title = new QLabel(
        QStringLiteral("<b>অক্ষর Okhor</b> — type English, read Bangla. "
                       "This window is the control centre; the keyboard "
                       "itself works in every app via IBus."),
        central);
    title->setWordWrap(true);
    root->addWidget(title);

    // ---- Typing test (live composition + candidates) ----
    auto *typingGroup = new QGroupBox(QStringLiteral("Typing test (live)"), central);
    auto *typingLayout = new QVBoxLayout(typingGroup);

    m_compose = new QLineEdit(typingGroup);
    m_compose->setPlaceholderText(
        QStringLiteral("type here, e.g. ami bangla bhalobashi"));
    typingLayout->addWidget(m_compose);

    m_compositionLabel = new QLabel(QStringLiteral("→"), typingGroup);
    m_compositionLabel->setObjectName(QStringLiteral("compositionLabel"));
    typingLayout->addWidget(m_compositionLabel);

    m_candidateRow = new QWidget(typingGroup);
    auto *candLayout = new QHBoxLayout(m_candidateRow);
    candLayout->setContentsMargins(0, 0, 0, 0);
    typingLayout->addWidget(m_candidateRow);

    m_outputView = new QPlainTextEdit(typingGroup);
    m_outputView->setReadOnly(true);
    m_outputView->setPlaceholderText(
        QStringLiteral("(committed Bangla appears here)"));
    m_outputView->setMaximumBlockCount(200);
    typingLayout->addWidget(m_outputView);

    auto *outButtons = new QHBoxLayout;
    auto *copyBtn = new QPushButton(QStringLiteral("Copy output"), typingGroup);
    connect(copyBtn, &QPushButton::clicked, this, &MainWindow::onCopyOutput);
    auto *clearBtn = new QPushButton(QStringLiteral("Clear output"), typingGroup);
    connect(clearBtn, &QPushButton::clicked, this, &MainWindow::onClearOutput);
    outButtons->addWidget(copyBtn);
    outButtons->addWidget(clearBtn);
    outButtons->addStretch(1);
    typingLayout->addLayout(outButtons);
    root->addWidget(typingGroup);

    // ---- Settings ----
    auto *settingsGroup = new QGroupBox(QStringLiteral("Settings"), central);
    auto *form = new QFormLayout(settingsGroup);

    m_layoutCombo = new QComboBox(settingsGroup);
    m_layoutCombo->addItems(EngineClient::layoutLabels());
    m_layoutCombo->setCurrentIndex(m_layoutIdx);
    form->addRow(QStringLiteral("Layout:"), m_layoutCombo);

    m_autocorrectCheck = new QCheckBox(
        QStringLiteral("Autocorrect: learn the word I commit "
                       "(off = commit without learning)"),
        settingsGroup);
    form->addRow(QStringLiteral(""), m_autocorrectCheck);

    m_candidateCountSpin = new QSpinBox(settingsGroup);
    m_candidateCountSpin->setRange(1, 9);
    form->addRow(QStringLiteral("Candidates shown:"), m_candidateCountSpin);

    m_themeCombo = new QComboBox(settingsGroup);
    m_themeCombo->addItems({QStringLiteral("Dark"), QStringLiteral("Light")});
    form->addRow(QStringLiteral("Theme:"), m_themeCombo);

    m_bijoyCheck =
        new QCheckBox(QStringLiteral("Bijoy output (legacy encoding)"), settingsGroup);
    form->addRow(QStringLiteral(""), m_bijoyCheck);

    m_topBarCheck = new QCheckBox(
        QStringLiteral("Show top bar (OpenBangla-style strip)"), settingsGroup);
    form->addRow(QStringLiteral(""), m_topBarCheck);
    root->addWidget(settingsGroup);

    // ---- User dictionary ----
    auto *dictGroup =
        new QGroupBox(QStringLiteral("Learned dictionary (your words)"), central);
    auto *dictLayout = new QVBoxLayout(dictGroup);
    m_userdictView = new QPlainTextEdit(dictGroup);
    m_userdictView->setReadOnly(true);
    m_userdictView->setPlaceholderText(
        QStringLiteral("(no learned words yet — commit a word to teach Okhor)"));
    dictLayout->addWidget(m_userdictView);
    auto *dictButtons = new QHBoxLayout;
    auto *refreshBtn = new QPushButton(QStringLiteral("Refresh"), dictGroup);
    connect(refreshBtn, &QPushButton::clicked, this,
            &MainWindow::onRefreshUserdict);
    auto *clearDictBtn =
        new QPushButton(QStringLiteral("Clear dictionary"), dictGroup);
    connect(clearDictBtn, &QPushButton::clicked, this,
            &MainWindow::onClearUserdict);
    dictButtons->addWidget(refreshBtn);
    dictButtons->addWidget(clearDictBtn);
    dictButtons->addStretch(1);
    dictLayout->addLayout(dictButtons);
    root->addWidget(dictGroup);

    m_statusLabel = new QLabel(QStringLiteral(""), central);
    m_statusLabel->setWordWrap(true);
    root->addWidget(m_statusLabel);

    setCentralWidget(central);

    // Candidate popup: a Popup frame anchored under the
    // compose field, shown while candidates exist.
    m_candidatePopup = new QListWidget(nullptr);
    m_candidatePopup->setWindowFlags(Qt::Popup | Qt::FramelessWindowHint);
    m_candidatePopup->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(m_candidatePopup, &QListWidget::itemClicked,
            [this](QListWidgetItem *item) {
                onPopupIndexChosen(m_candidatePopup->row(item));
            });
    connect(m_compose, &QLineEdit::textChanged, this,
            &MainWindow::onComposeTextChanged);
    m_compose->installEventFilter(this);

    connect(m_layoutCombo, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &MainWindow::onLayoutChanged);
    connect(m_autocorrectCheck, &QCheckBox::toggled, this,
            &MainWindow::onAutocorrectToggled);
    connect(m_candidateCountSpin, qOverload<int>(&QSpinBox::valueChanged), this,
            &MainWindow::onCandidateCountChanged);
    connect(m_themeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this,
            &MainWindow::onThemeChanged);
    connect(m_bijoyCheck, &QCheckBox::toggled, this, &MainWindow::onBijoyToggled);
    connect(m_topBarCheck, &QCheckBox::toggled, this, &MainWindow::onTopBarToggled);
}

void MainWindow::buildTray() {
    m_topBar = new TopBar();
    connect(m_topBar, &TopBar::cycleLayoutRequested, this, [this] {
        const int n = EngineClient::layoutIds().size();
        setLayoutIndex((m_layoutIdx + 1) % n, true);
    });
    connect(m_topBar, &TopBar::settingsRequested, this,
            &MainWindow::showSettings);

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        // Headless / no panel: window-only mode still works.
        return;
    }

    m_tray = new QSystemTrayIcon(this);
    m_tray->setIcon(trayIcon());
    m_tray->setToolTip(QStringLiteral("অক্ষর Okhor — Bangla keyboard"));

    auto *menu = new QMenu;

    m_trayTitleAction = menu->addAction(QStringLiteral("অক্ষর Okhor"));
    m_trayTitleAction->setEnabled(false);

    auto *layoutMenu = menu->addMenu(QStringLiteral("Layout"));
    auto *group = new QActionGroup(menu);
    group->setExclusive(true);
    const QStringList &labels = EngineClient::layoutLabels();
    for (int i = 0; i < labels.size(); ++i) {
        auto *act = layoutMenu->addAction(labels[i]);
        act->setCheckable(true);
        act->setChecked(i == m_layoutIdx);
        group->addAction(act);
        m_layoutActions << act;
        connect(act, &QAction::triggered, this, [this, i] {
            setLayoutIndex(i, true);
        });
    }

    m_trayBijoyAction = menu->addAction(QStringLiteral("Bijoy output"));
    m_trayBijoyAction->setCheckable(true);
    connect(m_trayBijoyAction, &QAction::toggled, this,
            &MainWindow::onBijoyToggled);

    m_trayTopBarAction = menu->addAction(QStringLiteral("Top bar"));
    m_trayTopBarAction->setCheckable(true);
    connect(m_trayTopBarAction, &QAction::toggled, this,
            &MainWindow::onTopBarToggled);

    menu->addSeparator();
    menu->addAction(QStringLiteral("Settings…"), this, &MainWindow::showSettings);
    menu->addAction(QStringLiteral("About…"), this, &MainWindow::showAbout);
    menu->addSeparator();
    menu->addAction(QStringLiteral("Quit Okhor"), this, &MainWindow::quitApp);

    m_tray->setContextMenu(menu);
    m_tray->show();
    connect(m_tray, &QSystemTrayIcon::activated, this,
            &MainWindow::trayActivated);
}

void MainWindow::trayActivated(int reason) {
    if (reason == QSystemTrayIcon::DoubleClick ||
        reason == QSystemTrayIcon::Trigger) {
        if (isVisible()) {
            hide();
        } else {
            show();
            raise();
            activateWindow();
        }
    }
}

void MainWindow::showSettings() {
    show();
    raise();
    activateWindow();
    m_compose->setFocus();
}

void MainWindow::showAbout() {
    QMessageBox::about(
        this, QStringLiteral("About Okhor"),
        QStringLiteral(
            "<b>অক্ষর Okhor %1</b><br><br>"
            "Bangla keyboard: type English, read Bangla — in every app "
            "(IBus on Linux, TSF on Windows, InputMethodKit on macOS).<br><br>"
            "Layouts: Avro Phonetic, Probhat, National, Munir Optima, "
            "Avro Easy, Bornona.<br><br>"
            "The full-screen terminal app (okhor-terminal (demo)) is still "
            "bundled for servers/SSH. Engine: libokhor C ABI "
            "(%2).<br><br>MIT licensed — see NOTICE.")
            .arg(QString::fromLatin1(kVersion),
                 m_engineOk ? m_engine->libraryPath()
                            : QStringLiteral("not loaded")));
}

void MainWindow::quitApp() {
    m_quitting = true;
    saveSettings();
    persistUserdict();
    qApp->quit();
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (!m_quitting && m_tray && m_tray->isVisible()) {
        // Closing the window parks Okhor in the tray, like
        // Avro/OpenBangla tray apps. Quit is in the tray menu.
        hide();
        event->ignore();
        m_statusLabel->setText(
            QStringLiteral("Okhor is still running in the system tray "
                           "(অ icon). Quit from the tray menu when done."));
        return;
    }
    saveSettings();
    persistUserdict();
    QMainWindow::closeEvent(event);
}

// ------------------------------------------------------------- settings

void MainWindow::loadSettings() {
    QSettings s(QStringLiteral("okhor"), QStringLiteral("okhor-gui"));
    m_layoutIdx = s.value(QStringLiteral("layout"), 0).toInt();
    if (m_layoutIdx < 0 ||
        m_layoutIdx >= EngineClient::layoutIds().size())
        m_layoutIdx = 0;
}

void MainWindow::saveSettings() {
    QSettings s(QStringLiteral("okhor"), QStringLiteral("okhor-gui"));
    s.setValue(QStringLiteral("layout"), m_layoutIdx);
    if (m_autocorrectCheck)
        s.setValue(QStringLiteral("autocorrect"),
                   m_autocorrectCheck->isChecked());
    if (m_candidateCountSpin)
        s.setValue(QStringLiteral("candidateCount"),
                   m_candidateCountSpin->value());
    if (m_themeCombo)
        s.setValue(QStringLiteral("themeDark"), m_themeCombo->currentIndex() == 0);
    if (m_bijoyCheck)
        s.setValue(QStringLiteral("bijoy"), m_bijoyCheck->isChecked());
    if (m_topBarCheck)
        s.setValue(QStringLiteral("topBar"), m_topBarCheck->isChecked());
}

void MainWindow::applyThemeDark(bool dark) {
    qApp->setStyleSheet(QString::fromLatin1(dark ? kDarkStyle : kLightStyle));
}

QString MainWindow::userdictPath() const {
    const QString env = qEnvironmentVariable("OKHOR_USERDICT");
    if (!env.isEmpty())
        return env;
    const QString base = QStandardPaths::writableLocation(
        QStandardPaths::GenericDataLocation);
    return base + QStringLiteral("/okhor/userdict.tsv");
}

void MainWindow::loadUserdictFile() {
    if (!m_engineOk)
        return;
    QFile f(userdictPath());
    if (f.open(QIODevice::ReadOnly | QIODevice::Text))
        m_engine->userdictImport(QString::fromUtf8(f.readAll()));
    refreshUserdictView();
}

void MainWindow::persistUserdict() {
    if (!m_engineOk)
        return;
    const QString path = userdictPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        f.write(m_engine->userdictExport().toUtf8());
    }
}

// ------------------------------------------------------------- layout/bijoy/theme

void MainWindow::setLayoutIndex(int index, bool announce) {
    const QStringList &ids = EngineClient::layoutIds();
    if (index < 0 || index >= ids.size())
        return;
    m_layoutIdx = index;
    if (m_engineOk)
        m_engine->setLayout(ids[index]);
    {
        const QSignalBlocker b(m_layoutCombo);
        m_layoutCombo->setCurrentIndex(index);
    }
    for (int i = 0; i < m_layoutActions.size(); ++i)
        m_layoutActions[i]->setChecked(i == index);
    if (m_trayTitleAction) {
        m_trayTitleAction->setText(
            QStringLiteral("অক্ষর Okhor — %1")
                .arg(EngineClient::layoutLabels()[index]));
    }
    saveSettings();
    if (announce)
        m_statusLabel->setText(QStringLiteral("Layout: %1").arg(
            EngineClient::layoutLabels()[index]));
    refreshAfterEngineChange();
}

void MainWindow::onLayoutChanged(int index) { setLayoutIndex(index, true); }

void MainWindow::onAutocorrectToggled(bool on) {
    saveSettings();
    m_statusLabel->setText(on ? QStringLiteral("Autocorrect/learn: on")
                              : QStringLiteral(
                                    "Autocorrect off: commits are not learned "
                                    "into your dictionary"));
}

void MainWindow::onCandidateCountChanged(int) {
    saveSettings();
    refreshAfterEngineChange();
}

void MainWindow::onThemeChanged(int index) {
    applyThemeDark(index == 0);
    saveSettings();
}

void MainWindow::onBijoyToggled(bool on) {
    {
        const QSignalBlocker b(m_bijoyCheck);
        if (m_bijoyCheck)
            m_bijoyCheck->setChecked(on);
    }
    if (m_trayBijoyAction) {
        const QSignalBlocker b(m_trayBijoyAction);
        m_trayBijoyAction->setChecked(on);
    }
    saveSettings();
    m_outputView->setPlainText(displayOutput());
    m_statusLabel->setText(
        on ? QStringLiteral("Output encoding: Bijoy (legacy)")
           : QStringLiteral("Output encoding: Unicode Bangla"));
    if (on && m_engineOk && !m_engine->hasBijoy()) {
        m_statusLabel->setText(QStringLiteral(
            "Bijoy on — but this libokhor build predates the "
            "okhor_unicode_to_bijoy export; output stays Unicode."));
    }
}

void MainWindow::onTopBarToggled(bool on) {
    {
        const QSignalBlocker b(m_topBarCheck);
        if (m_topBarCheck)
            m_topBarCheck->setChecked(on);
    }
    if (m_trayTopBarAction) {
        const QSignalBlocker b(m_trayTopBarAction);
        m_trayTopBarAction->setChecked(on);
    }
    if (m_topBar) {
        m_topBar->setVisible(on);
        if (on) {
            m_topBar->adjustSize();
            // Park it at the top-right of the primary screen.
            const QRect screen = QApplication::primaryScreen()->availableGeometry();
            m_topBar->move(screen.right() - m_topBar->width() - 12,
                           screen.top() + 8);
            syncTopBar(m_engineOk ? m_engine->composition() : QString());
        }
    }
    saveSettings();
}

void MainWindow::syncTopBar(const QString &composition) {
    if (m_topBar)
        m_topBar->setStatusText(
            EngineClient::layoutLabels().value(m_layoutIdx), composition);
}

// ------------------------------------------------------------- typing

bool MainWindow::onComposeKey(int key, Qt::KeyboardModifiers mods) {
    if (!m_engineOk)
        return false;
    const bool ctrl = mods & Qt::ControlModifier;

    // Space / Enter: commit top candidate (+ learn), like
    // every other Okhor shell.
    if (key == Qt::Key_Space || key == Qt::Key_Return || key == Qt::Key_Enter) {
        if (m_engine->composition().isEmpty() && key != Qt::Key_Space)
            return false;
        onCandidatePicked(0);
        return true; // consumed: we appended the space ourselves
    }
    // Digits 1-9 pick candidates while composing.
    if (!ctrl && key >= Qt::Key_1 && key <= Qt::Key_9) {
        const int idx = key - Qt::Key_1;
        const QStringList cands =
            m_engine->candidates(m_candidateCountSpin->value());
        if (idx < cands.size()) {
            onCandidatePicked(idx);
            return true;
        }
    }
    if (key == Qt::Key_Escape) {
        m_engine->reset();
        {
            const QSignalBlocker b(m_compose);
            m_compose->clear();
        }
        refreshAfterEngineChange();
        return true;
    }
    if (ctrl && key == Qt::Key_B) {
        onBijoyToggled(!m_bijoyCheck->isChecked());
        return true;
    }
    if (ctrl && key == Qt::Key_T) {
        const int n = EngineClient::layoutIds().size();
        setLayoutIndex((m_layoutIdx + 1) % n, true);
        return true;
    }
    return false;
}

void MainWindow::onComposeTextChanged(const QString &text) {
    if (!m_engineOk)
        return;
    // Sync the engine's raw input to the line edit without
    // resetting the (single-word) composition on each edit.
    const QString current = m_engine->input();
    if (text == current)
        return;
    if (text.startsWith(current)) {
        m_engine->feedText(text.mid(current.size()));
    } else if (current.startsWith(text)) {
        const int excess = current.size() - text.size();
        for (int i = 0; i < excess; ++i)
            m_engine->backspace();
    } else {
        m_engine->reset();
        m_engine->feedText(text);
    }
    refreshAfterEngineChange();
}

void MainWindow::onCandidatePicked(int index) {
    if (!m_engineOk)
        return;
    if (m_engine->input().isEmpty())
        return;
    const bool learn = m_autocorrectCheck->isChecked();
    const QString committed = m_engine->commit(index, learn);
    appendCommitted(committed, true);
    {
        const QSignalBlocker b(m_compose);
        m_compose->clear();
    }
    if (learn)
        persistUserdict();
    refreshUserdictView();
    refreshAfterEngineChange();
    m_statusLabel->setText(
        QStringLiteral("committed: %1%2").arg(committed,
                                              learn ? QString() : QStringLiteral(" (not learned — autocorrect off)")));
}

void MainWindow::appendCommitted(const QString &committed, bool trailingSpace) {
    m_output += committed;
    if (trailingSpace)
        m_output += QLatin1Char(' ');
    m_outputView->setPlainText(displayOutput());
    // Keep the caret after the inserted text.
    QTextCursor cur(m_outputView->document());
    cur.movePosition(QTextCursor::End);
    m_outputView->setTextCursor(cur);
}

QString MainWindow::displayOutput() const {
    if (m_bijoyCheck && m_bijoyCheck->isChecked() && m_engineOk)
        return m_engine->toBijoy(m_output);
    return m_output;
}

void MainWindow::onCopyOutput() {
    QApplication::clipboard()->setText(displayOutput());
    m_statusLabel->setText(QStringLiteral("Copied %1 characters to the clipboard")
                               .arg(displayOutput().size()));
}

void MainWindow::onClearOutput() {
    m_output.clear();
    m_outputView->clear();
    m_engine->reset();
    const QSignalBlocker b(m_compose);
    m_compose->clear();
    refreshAfterEngineChange();
}

void MainWindow::refreshAfterEngineChange() {
    const QString composition = m_engineOk ? m_engine->composition() : QString();
    m_compositionLabel->setText(
        QStringLiteral("→ %1").arg(composition.isEmpty()
                                        ? QStringLiteral("(type English)")
                                        : composition));

    // Keep the compose field showing the raw input (except
    // while the user is mid-edit we already synced it).
    if (m_engineOk) {
        const QString engInput = m_engine->input();
        if (m_compose->text() != engInput) {
            const QSignalBlocker b(m_compose);
            m_compose->setText(engInput);
        }
    }

    const QStringList cands = m_engineOk
        ? m_engine->candidates(m_candidateCountSpin->value())
        : QStringList();
    refreshCandidateUi(cands);
    syncTopBar(composition);
}

void MainWindow::refreshCandidateUi(const QStringList &cands) {
    // Inline buttons row.
    auto *layout = qobject_cast<QHBoxLayout *>(m_candidateRow->layout());
    QLayoutItem *item = nullptr;
    while ((item = layout->takeAt(0)) != nullptr) {
        if (item->widget())
            item->widget()->deleteLater();
        delete item;
    }
    for (int i = 0; i < cands.size(); ++i) {
        auto *btn = new QPushButton(
            QStringLiteral("%1. %2").arg(i + 1).arg(cands[i]), m_candidateRow);
        btn->setCheckable(false);
        connect(btn, &QPushButton::clicked, this,
                [this, i] { onCandidatePicked(i); });
        layout->addWidget(btn);
    }
    layout->addStretch(1);

    // Popup under the compose field.
    m_candidatePopup->clear();
    for (int i = 0; i < cands.size(); ++i)
        m_candidatePopup->addItem(QStringLiteral("%1. %2").arg(i + 1).arg(cands[i]));
    if (!cands.isEmpty() && isVisible() && m_compose->hasFocus()) {
        const QPoint below = m_compose->mapToGlobal(
            QPoint(0, m_compose->height() + 2));
        m_candidatePopup->move(below);
        m_candidatePopup->setMinimumWidth(m_compose->width());
        m_candidatePopup->show();
        m_candidatePopup->raise();
    } else {
        m_candidatePopup->hide();
    }
}

void MainWindow::onPopupIndexChosen(int row) {
    if (row < 0)
        return;
    m_candidatePopup->hide();
    onCandidatePicked(row);
    m_compose->setFocus();
}

// ------------------------------------------------------------- user dictionary

void MainWindow::onRefreshUserdict() { refreshUserdictView(); }

void MainWindow::refreshUserdictView() {
    if (!m_engineOk || !m_userdictView)
        return;
    const QString tsv = m_engine->userdictExport();
    QStringList lines;
    const QStringList raw = tsv.split(QLatin1Char('\n'), Qt::KeepEmptyParts);
    for (const QString &line : raw) {
        if (line.trimmed().isEmpty())
            continue;
        const QStringList cols = line.split(QLatin1Char('\t'));
        if (cols.size() >= 2)
            lines << QStringLiteral("%1  →  %2%3")
                         .arg(cols[0], cols[1],
                              cols.size() >= 3
                                  ? QStringLiteral("  (×%1)").arg(cols[2])
                                  : QString());
        else
            lines << line;
    }
    m_userdictView->setPlainText(lines.join(QLatin1Char('\n')));
    m_statusLabel->setText(
        QStringLiteral("%1 learned word(s)").arg(lines.size()));
}

void MainWindow::onClearUserdict() {
    if (!m_engineOk)
        return;
    auto answer = QMessageBox::question(
        this, QStringLiteral("Clear learned dictionary"),
        QStringLiteral("Forget every word Okhor learned from your typing? "
                       "This cannot be undone."),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;
    m_engine->userdictImport(QString());
    persistUserdict();
    refreshUserdictView();
    m_statusLabel->setText(QStringLiteral("Learned dictionary cleared."));
}

// ------------------------------------------------------------- event filter (keys)

bool MainWindow::eventFilter(QObject *obj, QEvent *event) {
    if (obj == m_compose && event->type() == QEvent::KeyPress) {
        auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Backspace &&
            (key->modifiers() & Qt::ControlModifier)) {
            if (m_engineOk) {
                m_engine->backspaceWord();
                refreshAfterEngineChange();
            }
            return true;
        }
        if (onComposeKey(key->key(), key->modifiers()))
            return true;
    }
    return QMainWindow::eventFilter(obj, event);
}

bool MainWindow::smokeTest() {
    if (!m_engineOk) {
        m_statusLabel->setText(QStringLiteral("smoke: engine not loaded"));
        return false;
    }
    m_engine->reset();
    m_engine->feedText(QStringLiteral("ami"));
    const QString comp = m_engine->composition();
    const QStringList cands = m_engine->candidates(6);
    if (comp.isEmpty() || cands.isEmpty()) {
        m_statusLabel->setText(
            QStringLiteral("smoke: no composition for 'ami'"));
        return false;
    }
    const QString committed = m_engine->commit(0, m_autocorrectCheck->isChecked());
    appendCommitted(committed, true);
    m_statusLabel->setText(
        QStringLiteral("smoke ok: ami -> %1 (candidates %2)")
            .arg(comp).arg(cands.join(QStringLiteral(", "))));
    return true;
}
