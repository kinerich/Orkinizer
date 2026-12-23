#include "data/database.h"

#include "domain/models.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>

namespace ork {

namespace {

QString queryError(const QString& context, const QSqlError& error)
{
    const QString detail = !error.databaseText().isEmpty() ? error.databaseText() : error.text();
    return context + QStringLiteral(": ") + detail;
}

Status exec(QSqlDatabase& db, const QString& sql)
{
    QSqlQuery query(db);
    if (!query.exec(sql)) {
        return Status::failure(queryError(QStringLiteral("Database statement failed"), query.lastError()));
    }
    return Status::success();
}

QStringList schemaStatements()
{
    return {
        QStringLiteral(R"SQL(
            CREATE TABLE goals (
                id TEXT PRIMARY KEY,
                title TEXT NOT NULL CHECK(length(trim(title)) > 0),
                description TEXT NOT NULL DEFAULT '',
                status TEXT NOT NULL CHECK(status IN ('active','achieved','paused','archived')),
                target_date TEXT NULL,
                created_at TEXT NOT NULL,
                updated_at TEXT NOT NULL
            )
        )SQL"),
        QStringLiteral(R"SQL(
            CREATE TABLE plans (
                id TEXT PRIMARY KEY,
                goal_id TEXT NULL REFERENCES goals(id) ON DELETE SET NULL,
                title TEXT NOT NULL CHECK(length(trim(title)) > 0),
                details TEXT NOT NULL DEFAULT '',
                planned_for_utc TEXT NULL,
                status TEXT NOT NULL CHECK(status IN ('planned','in_progress','done','cancelled')),
                created_at TEXT NOT NULL,
                updated_at TEXT NOT NULL
            )
        )SQL"),
        QStringLiteral(R"SQL(
            CREATE TABLE checklists (
                id TEXT PRIMARY KEY,
                kind TEXT NOT NULL CHECK(kind IN ('action','template')),
                goal_id TEXT NULL REFERENCES goals(id) ON DELETE CASCADE,
                plan_id TEXT NULL REFERENCES plans(id) ON DELETE CASCADE,
                title TEXT NOT NULL CHECK(length(trim(title)) > 0),
                description TEXT NOT NULL DEFAULT '',
                created_at TEXT NOT NULL,
                updated_at TEXT NOT NULL,
                CHECK (
                    (kind = 'template' AND goal_id IS NULL AND plan_id IS NULL)
                    OR
                    (kind = 'action' AND ((goal_id IS NOT NULL) + (plan_id IS NOT NULL) = 1))
                )
            )
        )SQL"),
        QStringLiteral(R"SQL(
            CREATE TABLE checklist_items (
                id TEXT PRIMARY KEY,
                checklist_id TEXT NOT NULL REFERENCES checklists(id) ON DELETE CASCADE,
                text TEXT NOT NULL CHECK(length(trim(text)) > 0),
                is_done INTEGER NOT NULL DEFAULT 0 CHECK(is_done IN (0, 1)),
                position INTEGER NOT NULL DEFAULT 0 CHECK(position >= 0),
                created_at TEXT NOT NULL,
                updated_at TEXT NOT NULL
            )
        )SQL"),
        QStringLiteral(R"SQL(
            CREATE TABLE checklist_tags (
                checklist_id TEXT NOT NULL REFERENCES checklists(id) ON DELETE CASCADE,
                tag TEXT NOT NULL CHECK(length(trim(tag)) > 0),
                PRIMARY KEY (checklist_id, tag)
            )
        )SQL"),
        QStringLiteral(R"SQL(
            CREATE TABLE notes (
                id TEXT PRIMARY KEY,
                goal_id TEXT NULL REFERENCES goals(id) ON DELETE SET NULL,
                title TEXT NOT NULL CHECK(length(trim(title)) > 0),
                body_markdown TEXT NOT NULL DEFAULT '',
                created_at TEXT NOT NULL,
                updated_at TEXT NOT NULL
            )
        )SQL"),
        QStringLiteral(R"SQL(
            CREATE TABLE note_tags (
                note_id TEXT NOT NULL REFERENCES notes(id) ON DELETE CASCADE,
                tag TEXT NOT NULL CHECK(length(trim(tag)) > 0),
                PRIMARY KEY (note_id, tag)
            )
        )SQL"),
        QStringLiteral(R"SQL(
            CREATE TABLE progress_entries (
                id TEXT PRIMARY KEY,
                goal_id TEXT NOT NULL REFERENCES goals(id) ON DELETE CASCADE,
                entry_date TEXT NOT NULL,
                summary TEXT NOT NULL CHECK(length(trim(summary)) > 0),
                improved TEXT NOT NULL DEFAULT '',
                achieved TEXT NOT NULL DEFAULT '',
                next_step TEXT NOT NULL DEFAULT '',
                created_at TEXT NOT NULL,
                updated_at TEXT NOT NULL
            )
        )SQL"),
        QStringLiteral(R"SQL(
            CREATE TABLE reminders (
                id TEXT PRIMARY KEY,
                title TEXT NOT NULL CHECK(length(trim(title)) > 0),
                notes TEXT NOT NULL DEFAULT '',
                anchor_local TEXT NOT NULL,
                timezone TEXT NOT NULL,
                recurrence TEXT NOT NULL CHECK(recurrence IN ('none','daily','weekly','monthly')),
                next_fire_at_utc TEXT NOT NULL,
                status TEXT NOT NULL CHECK(status IN ('scheduled','fired','done','dismissed')),
                goal_id TEXT NULL REFERENCES goals(id) ON DELETE SET NULL,
                plan_id TEXT NULL REFERENCES plans(id) ON DELETE SET NULL,
                checklist_item_id TEXT NULL REFERENCES checklist_items(id) ON DELETE SET NULL,
                last_notified_at_utc TEXT NULL,
                created_at TEXT NOT NULL,
                updated_at TEXT NOT NULL,
                CHECK (((goal_id IS NOT NULL) + (plan_id IS NOT NULL) + (checklist_item_id IS NOT NULL)) <= 1)
            )
        )SQL"),
        QStringLiteral("CREATE INDEX idx_plans_status_when ON plans(status, planned_for_utc)"),
        QStringLiteral("CREATE INDEX idx_plans_goal ON plans(goal_id)"),
        QStringLiteral("CREATE INDEX idx_checklists_goal ON checklists(goal_id)"),
        QStringLiteral("CREATE INDEX idx_checklists_plan ON checklists(plan_id)"),
        QStringLiteral("CREATE INDEX idx_checklists_kind ON checklists(kind)"),
        QStringLiteral("CREATE INDEX idx_checklist_items_checklist ON checklist_items(checklist_id, position)"),
        QStringLiteral("CREATE INDEX idx_checklist_tags_tag ON checklist_tags(tag)"),
        QStringLiteral("CREATE INDEX idx_notes_goal ON notes(goal_id)"),
        QStringLiteral("CREATE INDEX idx_note_tags_tag ON note_tags(tag)"),
        QStringLiteral("CREATE INDEX idx_progress_goal_date ON progress_entries(goal_id, entry_date DESC)"),
        QStringLiteral("CREATE INDEX idx_reminders_status_next ON reminders(status, next_fire_at_utc)"),
        QStringLiteral("CREATE INDEX idx_reminders_goal ON reminders(goal_id)"),
        QStringLiteral("CREATE INDEX idx_reminders_plan ON reminders(plan_id)"),
        QStringLiteral("CREATE INDEX idx_reminders_item ON reminders(checklist_item_id)"),
    };
}

} // namespace

Database::Database(QString path)
    : m_path(std::move(path))
    , m_connectionName(QStringLiteral("orkinizer_") + newId())
{
}

Database::~Database()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
        if (db.isValid() && db.isOpen()) {
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(m_connectionName);
}

Status Database::open()
{
    if (m_opened) {
        return Status::success();
    }
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        return Status::failure(QStringLiteral("The Qt SQLite driver (QSQLITE) is not available."));
    }
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_path.isEmpty() ? QStringLiteral(":memory:") : m_path);
    if (!db.open()) {
        return Status::failure(queryError(QStringLiteral("Could not open the Orkinizer database"), db.lastError()));
    }
    if (const Status status = exec(db, QStringLiteral("PRAGMA foreign_keys = ON")); !status.ok()) {
        return status;
    }
    if (const Status status = exec(db, QStringLiteral("PRAGMA busy_timeout = 5000")); !status.ok()) {
        return status;
    }
    if (m_path != QStringLiteral(":memory:")) {
        QSqlQuery wal(db);
        wal.exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    }
    m_opened = true;
    return migrate();
}

QSqlDatabase Database::handle() const
{
    return QSqlDatabase::database(m_connectionName);
}

Status Database::transaction(const std::function<Status()>& work)
{
    QSqlDatabase db = handle();
    if (!db.isValid() || !db.isOpen()) {
        return Status::failure(QStringLiteral("The database is not open."));
    }
    if (!db.transaction()) {
        return Status::failure(queryError(QStringLiteral("Could not start a database transaction"), db.lastError()));
    }
    Status result = work();
    if (!result.ok()) {
        db.rollback();
        return result;
    }
    if (!db.commit()) {
        const QString error = queryError(QStringLiteral("Could not commit the database transaction"), db.lastError());
        db.rollback();
        return Status::failure(error);
    }
    return Status::success();
}

Result<int> Database::schemaVersion() const
{
    QSqlQuery query(handle());
    if (!query.exec(QStringLiteral("PRAGMA user_version")) || !query.next()) {
        return Result<int>::failure(queryError(QStringLiteral("Could not read the schema version"), query.lastError()));
    }
    return Result<int>::success(query.value(0).toInt());
}

Status Database::migrate()
{
    QSqlDatabase db = handle();
    const Result<int> version = schemaVersion();
    if (!version.ok()) {
        return Status::failure(version.error);
    }
    if (version.value > kSchemaVersion) {
        return Status::failure(QStringLiteral("This database was created by a newer version of Orkinizer (schema %1).").arg(version.value));
    }
    if (version.value == kSchemaVersion) {
        return Status::success();
    }
    if (version.value < 0) {
        return Status::failure(QStringLiteral("The database schema version is invalid."));
    }

    if (!db.transaction()) {
        return Status::failure(queryError(QStringLiteral("Could not start the schema migration"), db.lastError()));
    }
    for (const QString& statement : schemaStatements()) {
        QSqlQuery query(db);
        if (!query.exec(statement)) {
            const QString error = queryError(QStringLiteral("Schema migration failed"), query.lastError());
            db.rollback();
            return Status::failure(error);
        }
    }
    {
        QSqlQuery query(db);
        if (!query.exec(QStringLiteral("PRAGMA user_version = %1").arg(kSchemaVersion))) {
            const QString error = queryError(QStringLiteral("Could not record the schema version"), query.lastError());
            db.rollback();
            return Status::failure(error);
        }
    }
    if (!db.commit()) {
        const QString error = queryError(QStringLiteral("Could not commit the schema migration"), db.lastError());
        db.rollback();
        return Status::failure(error);
    }
    return Status::success();
}

} // namespace ork
