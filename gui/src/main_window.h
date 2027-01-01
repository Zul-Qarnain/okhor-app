// Okhor GUI main window + system tray + top bar.
//
// This is the headline desktop app (like Avro Keyboard /
// OpenBangla Keyboard on Linux): a tray icon (অ), a settings
// window with a live typing-test area and clickable
// candidate popup, and an optional always-on-top top bar.
// The full-screen terminal app (okhor-terminal (demo)) stays
// available for servers/SSH; all input methods (IBus/TSF/IMK)
// keep working in every other app — this window is the
// control centre, not a replacement keyboard.
#pragma once

#include <QMainWindow>

class EngineClient;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QSystemTrayIcon;
class TopBar;

// Small frameless always-on-top strip (OpenBangla-style top
// bar): shows the active layout and live composition, with
// buttons to cycle layout and open Settings. Draggable.
class TopBar : public QWidget {
    Q_OBJECT
public:
    explicit TopBar(QWidget *parent = nullptr);
    void setStatusText(const QString &layoutLabel, const QString &composition);
signals:
    void cycleLayoutRequested();
    void settingsRequested();
protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
private:
    QLabel *m_label = nullptr;
    QPoint m_dragOffset;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    bool engineOk() const { return m_engineOk; }
    // Headless verification (--smoke-test): type "ami",
    // expect a non-empty Bangla composition, commit it.
    bool smokeTest();

public slots:
    void trayActivated(int reason);

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void onComposeTextChanged(const QString &text);
    bool onComposeKey(int key, Qt::KeyboardModifiers mods);
    void onCandidatePicked(int index);
    void onLayoutChanged(int index);
    void onAutocorrectToggled(bool on);
    void onCandidateCountChanged(int count);
    void onThemeChanged(int index);
    void onBijoyToggled(bool on);
    void onTopBarToggled(bool on);
    void onCopyOutput();
    void onClearOutput();
    void onRefreshUserdict();
    void onClearUserdict();
    void onPopupIndexChosen(int row);
    void showSettings();
    void showAbout();
    void quitApp();

private:
    void buildUi();
    void buildTray();
    void applyThemeDark(bool dark);
    void saveSettings();
    void loadSettings();
    void refreshAfterEngineChange();
    void refreshCandidateUi(const QStringList &cands);
    void appendCommitted(const QString &committed, bool trailingSpace);
    QString displayOutput() const;
    QString userdictPath() const;
    void persistUserdict();
    void refreshUserdictView();
    void loadUserdictFile();
    void syncTopBar(const QString &composition);
    QIcon trayIcon() const;
    void setLayoutIndex(int index, bool announce);

    EngineClient *m_engine = nullptr;
    bool m_engineOk = false;
    bool m_quitting = false;
    QString m_output;
    int m_layoutIdx = 0;

    QLineEdit *m_compose = nullptr;
    QLabel *m_compositionLabel = nullptr;
    QWidget *m_candidateRow = nullptr;
    QListWidget *m_candidatePopup = nullptr;
    QPlainTextEdit *m_outputView = nullptr;
    QLabel *m_statusLabel = nullptr;
    QComboBox *m_layoutCombo = nullptr;
    QCheckBox *m_autocorrectCheck = nullptr;
    QSpinBox *m_candidateCountSpin = nullptr;
    QComboBox *m_themeCombo = nullptr;
    QCheckBox *m_bijoyCheck = nullptr;
    QCheckBox *m_topBarCheck = nullptr;
    QPlainTextEdit *m_userdictView = nullptr;

    QSystemTrayIcon *m_tray = nullptr;
    TopBar *m_topBar = nullptr;
    QAction *m_trayBijoyAction = nullptr;
    QAction *m_trayTopBarAction = nullptr;
    QAction *m_trayTitleAction = nullptr;
    QList<QAction *> m_layoutActions;
};
