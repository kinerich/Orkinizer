#include "ui/settings_page.h"

#include "platform/clock.h"

#include "ui/dialogs.h"
#include "ui/icons.h"
#include "ui/theme.h"

#include <QClipboard>
#include <QDate>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace ork::ui {

namespace {

constexpr const char* kAppVersion = "1.0.0";

QFrame* settingsCard(const QString& title, const QString& iconName, QWidget* parent, QVBoxLayout*& layout)
{
    auto* frame = card(QStringLiteral("card"), parent);
    layout = new QVBoxLayout(frame);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(10);

    auto* header = new QHBoxLayout();
    header->setSpacing(8);
    auto* icon = new QLabel(frame);
    icon->setPixmap(icons::pixmap(iconName, QColor(theme::kAccent), 18));
    header->addWidget(icon);
    header->addWidget(label(title, "sectionTitle", frame), 1);
    layout->addLayout(header);
    return frame;
}

} // namespace

SettingsPage::SettingsPage(Database& database, BackupService& backupService, NotificationPort& notifier,
                           Clock& clock, QWidget* parent)
    : QWidget(parent)
    , m_database(database)
    , m_backupService(backupService)
    , m_notifier(notifier)
    , m_clock(clock)
{
    m_canvas = makePageCanvas(this);
    QWidget* host = m_canvas.content;

    m_canvas.layout->addWidget(label(QStringLiteral("Settings"), "pageTitle", host));
    m_canvas.layout->addWidget(wrapLabel(QStringLiteral("Notifications, backups, and everything else that keeps Orkinizer calm and predictable."),
                                         "pageSubtitle", host));

    // Notifications
    QVBoxLayout* notifyLayout = nullptr;
    QFrame* notifyCard = settingsCard(QStringLiteral("Notifications"), QStringLiteral("bell"), host, notifyLayout);
    notifyLayout->addWidget(wrapLabel(
        QStringLiteral("Reminders notify you through your desktop's notification service while Orkinizer is running. If Orkinizer is closed when a reminder is due, it moves into the in-app due banner and Today page at your next launch."),
        "muted", notifyCard));

    auto* backendRow = new QHBoxLayout();
    backendRow->setSpacing(10);
    QLabel* backendKey = label(QStringLiteral("Notification service"), "fieldLabel", notifyCard);
    backendKey->setFixedWidth(170);
    backendRow->addWidget(backendKey);
    m_backendLabel = label(QString(), "body", notifyCard);
    backendRow->addWidget(m_backendLabel);
    m_availabilityBadge = badge(QString(), "neutral", notifyCard);
    backendRow->addWidget(m_availabilityBadge);
    backendRow->addStretch(1);
    notifyLayout->addLayout(backendRow);

    auto* testRow = new QHBoxLayout();
    testRow->setSpacing(10);
    QPushButton* testButton = button(QStringLiteral("Send test notification"), "secondary", QStringLiteral("bell"), notifyCard);
    testButton->setObjectName(QStringLiteral("testNotificationButton"));
    connect(testButton, &QPushButton::clicked, this, [this]() { sendTestNotification(); });
    testRow->addWidget(testButton);
    m_testNoteLabel = wrapLabel(QString(), "meta", notifyCard);
    testRow->addWidget(m_testNoteLabel, 1);
    notifyLayout->addLayout(testRow);
    m_canvas.layout->addWidget(notifyCard);

    // Data & backup
    QVBoxLayout* dataLayout = nullptr;
    QFrame* dataCard = settingsCard(QStringLiteral("Data & backup"), QStringLiteral("download"), host, dataLayout);
    dataLayout->addWidget(wrapLabel(
        QStringLiteral("Everything lives in a local SQLite database. Export writes a portable JSON backup. Import replaces all current data, but always saves an automatic safety backup of your existing data first."),
        "muted", dataCard));

    auto* pathRow = new QHBoxLayout();
    pathRow->setSpacing(10);
    QLabel* pathKey = label(QStringLiteral("Database file"), "fieldLabel", dataCard);
    pathKey->setFixedWidth(170);
    pathKey->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    pathRow->addWidget(pathKey);
    m_pathLabel = wrapLabel(QString(), "body", dataCard);
    m_pathLabel->setObjectName(QStringLiteral("databasePathLabel"));
    m_pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pathRow->addWidget(m_pathLabel, 1);
    QToolButton* copyPath = iconButton(QStringLiteral("copy"), QStringLiteral("Copy database path"), "icon", dataCard);
    connect(copyPath, &QToolButton::clicked, this, [this]() { copyDatabasePath(); });
    pathRow->addWidget(copyPath, 0, Qt::AlignTop);
    dataLayout->addLayout(pathRow);

    auto* backupRow = new QHBoxLayout();
    backupRow->setSpacing(8);
    QPushButton* exportButton = button(QStringLiteral("Export backup…"), "primary", QStringLiteral("download"), dataCard);
    exportButton->setObjectName(QStringLiteral("exportBackupButton"));
    connect(exportButton, &QPushButton::clicked, this, [this]() { exportBackup(); });
    backupRow->addWidget(exportButton);
    QPushButton* importButton = button(QStringLiteral("Import backup…"), "secondary", QStringLiteral("upload"), dataCard);
    importButton->setObjectName(QStringLiteral("importBackupButton"));
    connect(importButton, &QPushButton::clicked, this, [this]() { importBackup(); });
    backupRow->addWidget(importButton);
    backupRow->addStretch(1);
    dataLayout->addSpacing(2);
    dataLayout->addLayout(backupRow);
    dataLayout->addWidget(wrapLabel(
        QStringLiteral("Import is a full replace, not a merge. If a file is malformed or refers to missing records, nothing is changed. Safety backups are saved under: %1").arg(QDir::toNativeSeparators(backupDirectory())),
        "meta", dataCard));
    m_canvas.layout->addWidget(dataCard);

    // About
    QVBoxLayout* aboutLayout = nullptr;
    QFrame* aboutCard = settingsCard(QStringLiteral("About Orkinizer"), QStringLiteral("leaf"), host, aboutLayout);
    m_versionLabel = label(QString(), "body", aboutCard);
    aboutLayout->addWidget(m_versionLabel);
    aboutLayout->addWidget(wrapLabel(
        QStringLiteral("A local-first life organizer for goals, future plans, checklists, learning notes, progress reflections, and reminders. Your data stays on this computer unless you export it."),
        "muted", aboutCard));
    aboutLayout->addWidget(wrapLabel(
        QStringLiteral("Built with C++20 and Qt 6 Widgets. The bundled Inter typeface is © The Inter Project Authors and licensed under the SIL Open Font License 1.1; the license text is included with the application. Icons are original line icons made for Orkinizer."),
        "meta", aboutCard));
    m_canvas.layout->addWidget(aboutCard);

    m_canvas.layout->addStretch(1);
    refresh();
}

void SettingsPage::refresh()
{
    m_backendLabel->setText(m_notifier.backendName());
    const bool available = m_notifier.isAvailable();
    m_availabilityBadge->setText(available ? QStringLiteral("Available") : QStringLiteral("Unavailable"));
    setTone(m_availabilityBadge, available ? "accent" : "warning");
    m_pathLabel->setText(m_database.path().isEmpty() || m_database.path() == QStringLiteral(":memory:")
                             ? QStringLiteral("In-memory database (not saved to disk)")
                             : QDir::toNativeSeparators(QFileInfo(m_database.path()).absoluteFilePath()));
    const Result<int> schema = m_database.schemaVersion();
    m_versionLabel->setText(QStringLiteral("Orkinizer %1  ·  Database schema v%2  ·  Backup format v%3")
                                .arg(QString::fromLatin1(kAppVersion))
                                .arg(schema.ok() ? schema.value : 0)
                                .arg(BackupService::kFormatVersion));
    if (m_testNoteLabel->text().isEmpty()) {
        m_testNoteLabel->setText(available
            ? QStringLiteral("Notifications are delivered by your desktop session.")
            : QStringLiteral("System notifications are unavailable; reminders still appear in the in-app due banner."));
    }
}

QString SettingsPage::backupDirectory() const
{
    if (!m_database.path().isEmpty() && m_database.path() != QStringLiteral(":memory:")) {
        return QFileInfo(m_database.path()).absoluteDir().filePath(QStringLiteral("backups"));
    }
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) base = QDir::homePath() + QStringLiteral("/.local/share/Orkinizer");
    return QDir(base).filePath(QStringLiteral("backups"));
}

QString SettingsPage::suggestedExportPath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (dir.isEmpty() || !QDir(dir).exists()) dir = QDir::homePath();
    return QDir(dir).filePath(QStringLiteral("orkinizer-backup-%1.json").arg(m_clock.nowUtc().toLocalTime().date().toString(QStringLiteral("yyyyMMdd"))));
}

void SettingsPage::copyDatabasePath()
{
    if (!m_database.path().isEmpty() && m_database.path() != QStringLiteral(":memory:")) {
        QGuiApplication::clipboard()->setText(QFileInfo(m_database.path()).absoluteFilePath());
        emit notifyRequested(QStringLiteral("Database path copied."), false);
    }
}

void SettingsPage::sendTestNotification()
{
    if (!m_notifier.isAvailable()) {
        m_testNoteLabel->setText(QStringLiteral("System notifications are unavailable right now. Reminders still appear in the in-app due banner."));
        QMessageBox::information(this, QStringLiteral("System notifications are unavailable"),
                                 QStringLiteral("Orkinizer cannot reach a desktop notification service right now. Due reminders will still appear in the in-app due banner and on the Today page."));
        return;
    }
    const bool shown = m_notifier.show(QStringLiteral("Orkinizer"), QStringLiteral("Test notification — reminders will look like this."));
    if (!shown) {
        m_testNoteLabel->setText(QStringLiteral("The notification service did not accept the test notification."));
        QMessageBox::warning(this, QStringLiteral("Test notification failed"),
                             QStringLiteral("The desktop notification service did not accept the notification. In-app reminders and the due banner will still work."));
        return;
    }
    m_testNoteLabel->setText(QStringLiteral("Test notification sent. If you don't see it, check your desktop's Do Not Disturb setting."));
    emit notifyRequested(QStringLiteral("Test notification sent."), false);
}

void SettingsPage::exportBackup()
{
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export Orkinizer backup"), suggestedExportPath(),
                                                QStringLiteral("Orkinizer backup (*.json);;All files (*)"));
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().isEmpty()) {
        path += QStringLiteral(".json");
    }
    const Status status = m_backupService.exportToFile(path);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Export failed"), status.error);
        return;
    }
    emit notifyRequested(QStringLiteral("Backup exported to %1").arg(QDir::toNativeSeparators(path)), false);
}

void SettingsPage::importBackup()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Import Orkinizer backup"), QString(),
                                                      QStringLiteral("Orkinizer backup (*.json);;All files (*)"));
    if (path.isEmpty()) return;

    const QString message = QStringLiteral("Importing \"%1\" will replace all goals, plans, checklists, notes, reminders, and progress updates currently in Orkinizer.\n\nBefore anything is replaced, an automatic safety backup of your current data is saved to:\n%2\n\nImport is a full replace, not a merge.")
                                .arg(QDir::toNativeSeparators(path), QDir::toNativeSeparators(backupDirectory()));
    if (!confirmDestructive(this, QStringLiteral("Replace all current data?"), message, QStringLiteral("Replace data"))) {
        return;
    }

    ImportSummary summary;
    const Status status = m_backupService.importFromFile(path, backupDirectory(), &summary);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Import failed"),
                             status.error + QStringLiteral("\n\nYour existing data was not replaced."));
        return;
    }
    refresh();
    emit dataChanged();

    const QString details = QStringLiteral("Imported:\n• %1 goals\n• %2 plans\n• %3 checklists (%4 checklist steps)\n• %5 notes\n• %6 progress updates\n• %7 reminders\n\nA safety backup of your previous data was saved to:\n%8")
                                .arg(summary.goals).arg(summary.plans).arg(summary.checklists).arg(summary.checklistItems)
                                .arg(summary.notes).arg(summary.progressEntries).arg(summary.reminders)
                                .arg(QDir::toNativeSeparators(summary.preImportBackupPath));
    QMessageBox::information(this, QStringLiteral("Import complete"), details);
    emit notifyRequested(QStringLiteral("Backup imported."), false);
}

} // namespace ork::ui
