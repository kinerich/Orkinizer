#include "data/database.h"
#include "platform/clock.h"
#include "platform/linux_notifier.h"
#include "platform/notification_port.h"
#include "ui/icons.h"
#include "ui/main_window.h"
#include "ui/theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QStandardPaths>

#include <memory>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Orkinizer"));
    QApplication::setApplicationVersion(QStringLiteral(ORKINIZER_VERSION));
    QApplication::setOrganizationName(QStringLiteral("Orkinizer"));
    QApplication::setOrganizationDomain(QStringLiteral("orkinizer.app"));
    QApplication::setDesktopFileName(QStringLiteral("app.orkinizer.Orkinizer"));
    QApplication::setWindowIcon(ork::ui::icons::appIcon());

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Orkinizer — a calm, local-first life organizer."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption dbOption(QStringList() << QStringLiteral("db"),
                                QStringLiteral("Use a specific SQLite database file (mainly for testing)."),
                                QStringLiteral("path"));
    parser.addOption(dbOption);
    parser.process(app);

    QString dbPath;
    if (parser.isSet(dbOption)) {
        dbPath = parser.value(dbOption);
    } else {
        const QString envOverride = qEnvironmentVariable("ORKINIZER_DB_PATH");
        if (!envOverride.isEmpty()) {
            dbPath = envOverride;
        } else {
            QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            if (dataDir.isEmpty()) dataDir = QDir::homePath() + QStringLiteral("/.local/share/Orkinizer");
            dbPath = QDir(dataDir).filePath(QStringLiteral("orkinizer.db"));
        }
    }

    if (dbPath != QStringLiteral(":memory:")) {
        const QFileInfo info(dbPath);
        if (!QDir().mkpath(info.absolutePath())) {
            QMessageBox::critical(nullptr, QStringLiteral("Could not start Orkinizer"),
                                  QStringLiteral("Orkinizer could not create its data folder:\n%1")
                                      .arg(QDir::toNativeSeparators(info.absolutePath())));
            return 1;
        }
    }

    ork::Database database(dbPath);
    const ork::Status opened = database.open();
    if (!opened.ok()) {
        QMessageBox::critical(nullptr, QStringLiteral("Could not open your data"),
                              QStringLiteral("Orkinizer could not open its local database:\n%1\n\n%2")
                                  .arg(QDir::toNativeSeparators(dbPath), opened.error));
        return 1;
    }

    ork::ui::theme::applyTheme(app);

    ork::SystemClock clock;
    ork::LinuxNotifier linuxNotifier;
    ork::NullNotifier fallbackNotifier;
    ork::NotificationPort& notifier =
        linuxNotifier.isAvailable() ? static_cast<ork::NotificationPort&>(linuxNotifier)
                                    : static_cast<ork::NotificationPort&>(fallbackNotifier);

    ork::ui::MainWindow window(database, clock, notifier);
    window.show();
    window.start();

    return app.exec();
}
