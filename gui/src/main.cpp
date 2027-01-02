// Okhor GUI entry point: the desktop tray/settings app
// (Qt6 Widgets). Opens the settings window; close hides to
// the tray when a panel is available (Quit lives in the
// tray menu). `--tray` starts straight into the tray,
// `--smoke-test` is the headless CI check (type "ami" via
// the real engine, print the composition, exit 0/1).
#include "main_window.h"

#include <QApplication>
#include <QCoreApplication>
#include <cstdio>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("okhor"));
    QCoreApplication::setApplicationName(QStringLiteral("okhor-gui"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.5.1"));

    const QStringList args = QCoreApplication::arguments();
    if (args.contains(QStringLiteral("--help")) || args.contains(QStringLiteral("-h"))) {
        std::printf(
            "Okhor GUI (অক্ষর) — Bangla keyboard control centre\n"
            "Usage: okhor-gui [--tray|--smoke-test|--version|--help]\n"
            "  (no flag)  open the Settings window (typing test inside)\n"
            "  --tray     start in the system tray, window hidden\n"
            "  --smoke-test  headless engine check, then exit\n"
            "The keyboard itself works in every app via the IBus\n"
            "engine (Linux). The terminal demo is ./okhor-app.\n");
        return 0;
    }
    if (args.contains(QStringLiteral("--version"))) {
        std::printf("okhor-gui 0.5.1\n");
        return 0;
    }

    MainWindow window;

    if (args.contains(QStringLiteral("--smoke-test"))) {
        const bool ok = window.smokeTest();
        std::printf("okhor-gui smoke-test: %s\n", ok ? "OK" : "FAIL");
        std::fflush(stdout);
        return ok ? 0 : 1;
    }

    if (!args.contains(QStringLiteral("--tray")))
        window.show();

    return app.exec();
}
