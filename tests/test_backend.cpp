#include "data/database.h"
#include "domain/reminder_schedule.h"
#include "domain/validation.h"
#include "platform/clock.h"
#include "platform/reminder_scheduler.h"
#include "services/backup_service.h"
#include "services/checklist_service.h"
#include "services/goal_service.h"
#include "services/library_service.h"
#include "services/plan_service.h"
#include "services/reminder_service.h"
#include "services/today_service.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

using namespace ork;

namespace {

class FakeClock final : public Clock {
public:
    explicit FakeClock(QDateTime start = QDateTime(QDate(2026, 3, 1), QTime(12, 0), QTimeZone::UTC))
        : m_now(std::move(start))
    {
    }

    QDateTime nowUtc() const override { return m_now; }
    void set(const QDateTime& utc) { m_now = utc.toUTC(); }
    void advanceSecs(qint64 seconds) { m_now = m_now.addSecs(seconds); }

private:
    QDateTime m_now;
};

class RecordingNotifier final : public NotificationPort {
public:
    bool available = true;
    bool accept = true;
    QList<QPair<QString, QString>> sent;

    bool isAvailable() const override { return available; }
    bool show(const QString& title, const QString& body) override
    {
        if (!accept) return false;
        sent.append({title, body});
        return true;
    }
    QString backendName() const override { return QStringLiteral("Recording notifier"); }
};

struct Fixture {
    Database db{QStringLiteral(":memory:")};
    FakeClock clock;

    bool open()
    {
        return db.open().ok();
    }
};

GoalInput goalInput(const QString& title)
{
    GoalInput input;
    input.title = title;
    input.description = QStringLiteral("Description for ") + title;
    input.status = GoalStatus::Active;
    return input;
}

PlanInput planInput(const QString& title, const std::optional<Id>& goalId = std::nullopt,
                    const std::optional<QDateTime>& when = std::nullopt)
{
    PlanInput input;
    input.title = title;
    input.details = QStringLiteral("Details for ") + title;
    input.goalId = goalId;
    input.plannedForUtc = when;
    return input;
}

ChecklistInput checklistInput(const QString& title, const QStringList& tags = {})
{
    ChecklistInput input;
    input.title = title;
    input.description = QStringLiteral("Description for ") + title;
    input.tags = tags;
    return input;
}

NoteInput noteInput(const QString& title, const QStringList& tags = {}, const std::optional<Id>& goalId = std::nullopt)
{
    NoteInput input;
    input.title = title;
    input.bodyMarkdown = QStringLiteral("# %1\n\nSome **markdown** body for search.").arg(title);
    input.tags = tags;
    input.goalId = goalId;
    return input;
}

ReminderScheduleInput scheduleInput(const QDate& date, const QTime& time, const QByteArray& zone,
                                    Recurrence recurrence = Recurrence::None)
{
    ReminderScheduleInput schedule;
    schedule.anchorDate = date;
    schedule.anchorTime = time;
    schedule.timezoneId = zone;
    schedule.recurrence = recurrence;
    return schedule;
}

ReminderDetailsInput detailsInput(const QString& title)
{
    ReminderDetailsInput details;
    details.title = title;
    details.notes = QStringLiteral("Notes for ") + title;
    return details;
}

ReminderInput reminderInput(const QString& title, const QDate& date, const QTime& time,
                            const QByteArray& zone = QByteArrayLiteral("UTC"),
                            Recurrence recurrence = Recurrence::None)
{
    ReminderInput input;
    input.details = detailsInput(title);
    input.schedule = scheduleInput(date, time, zone, recurrence);
    return input;
}

struct RichData {
    Id goalId;
    Id planId;
    Id templateId;
    Id actionChecklistId;
    Id actionItemId;
    Id noteId;
    Id progressId;
    Id reminderId;
    Id templateItemId;
};

RichData seedRichData(Database& db, FakeClock& clock)
{
    const QDateTime now = clock.nowUtc();
    GoalService goals(db, clock);
    PlanService plans(db, clock);
    ChecklistService checklists(db, clock);
    LibraryService library(db, clock);
    ReminderService reminders(db, clock);

    RichData ids;
    const auto goal = goals.create(goalInput(QStringLiteral("Learn Rust")));
    Q_ASSERT(goal.ok());
    ids.goalId = goal.value;

    const auto templateId = checklists.createTemplate(
        checklistInput(QStringLiteral("Weekly review"), {QStringLiteral("#Weekly"), QStringLiteral("Review")}),
        {QStringLiteral("Clear inbox"), QStringLiteral("Review calendar"), QStringLiteral("Pick next week's focus")});
    Q_ASSERT(templateId.ok());
    ids.templateId = templateId.value;
    const auto templateItems = checklists.items(ids.templateId);
    Q_ASSERT(templateItems.ok() && !templateItems.value.isEmpty());
    ids.templateItemId = templateItems.value.first().id;

    PlanInput plan = planInput(QStringLiteral("Read Rust book"), ids.goalId,
                               QDateTime(QDate(2026, 3, 5), QTime(18, 0), QTimeZone::UTC));
    plan.status = PlanStatus::InProgress;
    const auto planId = plans.create(plan);
    Q_ASSERT(planId.ok());
    ids.planId = planId.value;

    const auto copied = checklists.copyTemplateToPlan(ids.templateId, ids.planId);
    Q_ASSERT(copied.ok());
    ids.actionChecklistId = copied.value;
    const auto actionItems = checklists.items(ids.actionChecklistId);
    Q_ASSERT(actionItems.ok() && !actionItems.value.isEmpty());
    ids.actionItemId = actionItems.value.first().id;
    Q_ASSERT(checklists.setItemDone(ids.actionItemId, true).ok());

    NoteInput note = noteInput(QStringLiteral("Ownership notes"), {QStringLiteral("Rust"), QStringLiteral("#Learning")}, ids.goalId);
    const auto noteId = library.createNote(note);
    Q_ASSERT(noteId.ok());
    ids.noteId = noteId.value;

    ProgressInput progress;
    progress.entryDate = QDate(2026, 2, 27);
    progress.summary = QStringLiteral("Finished chapter 4");
    progress.improved = QStringLiteral("Borrow checker intuition");
    progress.achieved = QStringLiteral("Two exercises");
    progress.nextStep = QStringLiteral("Read chapter 5");
    const auto progressId = goals.addProgress(ids.goalId, progress);
    Q_ASSERT(progressId.ok());
    ids.progressId = progressId.value;

    ReminderInput reminder = reminderInput(QStringLiteral("Study reminder"), QDate(2026, 3, 2), QTime(9, 0),
                                           QByteArrayLiteral("UTC"), Recurrence::Weekly);
    reminder.details.planId = ids.planId;
    const auto reminderId = reminders.create(reminder);
    Q_ASSERT(reminderId.ok());
    ids.reminderId = reminderId.value;

    clock.set(now);
    return ids;
}

QJsonObject readJsonObject(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

} // namespace

class BackendTests : public QObject {
    Q_OBJECT

private slots:
    void scheduleMath();
    void validationAndTags();
    void databaseMigrationAndConstraints();
    void goalsCrudAndProgress();
    void plansAndCascades();
    void checklistsTemplatesAndCopy();
    void notesSearchAndTags();
    void remindersLifecycleAndRecurrence();
    void reminderValidationAndLinks();
    void reminderSchedulerFiring();
    void todayDashboard();
    void backupRoundTripAndRejections();
};

void BackendTests::scheduleMath()
{
    const QTimeZone newYork("America/New_York");
    QVERIFY(newYork.isValid());

    // Standard time: 2026-03-07 09:00 EST = 14:00 UTC.
    const auto winter = schedule::localToUtc(QDate(2026, 3, 7), QTime(9, 0), newYork);
    QVERIFY(winter.has_value());
    QCOMPARE(winter->toUTC(), QDateTime(QDate(2026, 3, 7), QTime(14, 0), QTimeZone::UTC));

    // Daily recurrence keeps local 09:00 across the spring DST transition (2026-03-08).
    const auto afterWinter = schedule::nextOccurrence(QDate(2026, 3, 7), QTime(9, 0), newYork, Recurrence::Daily,
                                                      QDateTime(QDate(2026, 3, 7), QTime(14, 0), QTimeZone::UTC));
    QVERIFY(afterWinter.has_value());
    QCOMPARE(afterWinter->toUTC(), QDateTime(QDate(2026, 3, 8), QTime(13, 0), QTimeZone::UTC));

    // Daily recurrence keeps local 09:00 across the fall DST transition (2026-11-01).
    const auto afterFall = schedule::nextOccurrence(QDate(2026, 10, 31), QTime(9, 0), newYork, Recurrence::Daily,
                                                    QDateTime(QDate(2026, 10, 31), QTime(13, 0), QTimeZone::UTC));
    QVERIFY(afterFall.has_value());
    QCOMPARE(afterFall->toUTC(), QDateTime(QDate(2026, 11, 1), QTime(14, 0), QTimeZone::UTC));

    // Nonexistent wall time in DST gap resolves to the first valid instant after the gap: 02:30 -> 03:00 EDT = 07:00 UTC.
    const auto gap = schedule::localToUtc(QDate(2026, 3, 8), QTime(2, 30), newYork);
    QVERIFY(gap.has_value());
    QCOMPARE(gap->toUTC(), QDateTime(QDate(2026, 3, 8), QTime(7, 0), QTimeZone::UTC));

    // Ambiguous wall time in fall-back resolves to the earlier instant: 01:30 EDT = 05:30 UTC.
    const auto ambiguous = schedule::localToUtc(QDate(2026, 11, 1), QTime(1, 30), newYork);
    QVERIFY(ambiguous.has_value());
    QCOMPARE(ambiguous->toUTC(), QDateTime(QDate(2026, 11, 1), QTime(5, 30), QTimeZone::UTC));

    // Monthly recurrence clamps Jan 31 to the end of February, then returns to the 31st in March.
    const QTimeZone utc = QTimeZone::UTC;
    const auto feb = schedule::nextOccurrence(QDate(2026, 1, 31), QTime(10, 0), utc, Recurrence::Monthly,
                                              QDateTime(QDate(2026, 1, 31), QTime(10, 0), QTimeZone::UTC));
    QVERIFY(feb.has_value());
    QCOMPARE(feb->toUTC(), QDateTime(QDate(2026, 2, 28), QTime(10, 0), QTimeZone::UTC));
    const auto mar = schedule::nextOccurrence(QDate(2026, 1, 31), QTime(10, 0), utc, Recurrence::Monthly,
                                              QDateTime(QDate(2026, 2, 28), QTime(10, 0), QTimeZone::UTC));
    QVERIFY(mar.has_value());
    QCOMPARE(mar->toUTC(), QDateTime(QDate(2026, 3, 31), QTime(10, 0), QTimeZone::UTC));

    // Weekly recurrence keeps the weekday and local time; 2026-03-07 is a Saturday.
    const auto weekly = schedule::nextOccurrence(QDate(2026, 3, 1), QTime(9, 0), newYork, Recurrence::Weekly,
                                                 QDateTime(QDate(2026, 3, 7), QTime(15, 0), QTimeZone::UTC));
    QVERIFY(weekly.has_value());
    QCOMPARE(weekly->toUTC(), QDateTime(QDate(2026, 3, 8), QTime(13, 0), QTimeZone::UTC));

    // None recurrence returns only the future anchor.
    QVERIFY(!schedule::nextOccurrence(QDate(2026, 3, 1), QTime(9, 0), utc, Recurrence::None,
                                      QDateTime(QDate(2026, 3, 1), QTime(9, 0), QTimeZone::UTC)).has_value());
    const auto oneTime = schedule::nextOccurrence(QDate(2026, 3, 1), QTime(9, 0), utc, Recurrence::None,
                                                  QDateTime(QDate(2026, 3, 1), QTime(8, 59), QTimeZone::UTC));
    QVERIFY(oneTime.has_value());
    QCOMPARE(oneTime->toUTC(), QDateTime(QDate(2026, 3, 1), QTime(9, 0), QTimeZone::UTC));
}

void BackendTests::validationAndTags()
{
    QCOMPARE(validation::normalizeTag(QStringLiteral("  ##Weekly Review  ")), QStringLiteral("weekly-review"));
    const auto tags = validation::normalizeTags({QStringLiteral("Rust"), QStringLiteral("#rust"), QStringLiteral(" C++ "),
                                                 QStringLiteral("deep_work"), QStringLiteral("a+b"), QStringLiteral("v1.2")});
    QVERIFY(tags.ok());
    QCOMPARE(tags.value, QStringList({QStringLiteral("rust"), QStringLiteral("c++"), QStringLiteral("deep_work"),
                                      QStringLiteral("a+b"), QStringLiteral("v1.2")}));
    QVERIFY(!validation::normalizeTags({QStringLiteral("bad tag!")}).ok());
    QVERIFY(!validation::normalizeTags({QString(validation::kMaxTagLength + 1, QLatin1Char('a'))}).ok());
    QStringList tooMany;
    for (int i = 0; i <= validation::kMaxTagCount; ++i) tooMany.append(QStringLiteral("t%1").arg(i));
    QVERIFY(!validation::normalizeTags(tooMany).ok());

    const auto parsed = validation::parseTagsText(QStringLiteral("one, #Two, , three"));
    QVERIFY(parsed.ok());
    QCOMPARE(parsed.value, QStringList({QStringLiteral("one"), QStringLiteral("two"), QStringLiteral("three")}));

    QVERIFY(!validation::validateGoalInput(GoalInput{}).isEmpty());
    GoalInput longGoal = goalInput(QStringLiteral("ok"));
    longGoal.title = QString(validation::kMaxTitleLength + 1, QLatin1Char('x'));
    QVERIFY(!validation::validateGoalInput(longGoal).isEmpty());

    PlanInput plan = planInput(QStringLiteral("ok"));
    plan.plannedForUtc = QDateTime();
    QVERIFY(!validation::validatePlanInput(plan).isEmpty());

    ProgressInput progress;
    progress.entryDate = QDate(2026, 3, 1);
    QVERIFY(!validation::validateProgressInput(progress).isEmpty());
    progress.summary = QStringLiteral("Did the thing");
    QVERIFY(validation::validateProgressInput(progress).isEmpty());

    ReminderDetailsInput details = detailsInput(QStringLiteral("ok"));
    details.goalId = QStringLiteral("a");
    details.planId = QStringLiteral("b");
    QVERIFY(!validation::validateReminderDetailsInput(details).isEmpty());

    ReminderScheduleInput schedule = scheduleInput(QDate(2026, 3, 1), QTime(9, 0), QByteArrayLiteral("Not/AZone"));
    QVERIFY(!validation::validateReminderScheduleInput(schedule).isEmpty());

    QVERIFY(validation::isUuid(newId()));
    QVERIFY(!validation::isUuid(QStringLiteral("not-a-uuid")));
    QCOMPARE(validation::truncated(QStringLiteral("abcdef"), 4), QStringLiteral("abc…"));
}

void BackendTests::databaseMigrationAndConstraints()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("nested/test.db"));
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));

    {
        Database db(path);
        QVERIFY2(db.open().ok(), qPrintable(db.open().error));
        const auto version = db.schemaVersion();
        QVERIFY(version.ok());
        QCOMPARE(version.value, Database::kSchemaVersion);
        QCOMPARE(version.value, 1);

        // Migration is idempotent on reopen.
        Database second(path);
        const Status opened = second.open();
        QVERIFY2(opened.ok(), qPrintable(opened.error));
        const auto secondVersion = second.schemaVersion();
        QVERIFY(secondVersion.ok());
        QCOMPARE(secondVersion.value, 1);

        // Direct SQL violating CHECK constraints is rejected.
        QSqlQuery bad(db.handle());
        QVERIFY(!bad.exec(QStringLiteral("INSERT INTO goals (id, title, description, status, created_at, updated_at) "
                                         "VALUES ('00000000-0000-4000-8000-000000000001', '   ', '', 'active', "
                                         "'2026-01-01T00:00:00Z', '2026-01-01T00:00:00Z')")));
        QSqlQuery badStatus(db.handle());
        QVERIFY(!badStatus.exec(QStringLiteral("INSERT INTO goals (id, title, description, status, created_at, updated_at) "
                                               "VALUES ('00000000-0000-4000-8000-000000000002', 'Title', '', 'bogus', "
                                               "'2026-01-01T00:00:00Z', '2026-01-01T00:00:00Z')")));

        // Foreign keys are enforced.
        QSqlQuery orphanPlan(db.handle());
        QVERIFY(!orphanPlan.exec(QStringLiteral("INSERT INTO plans (id, goal_id, title, details, status, created_at, updated_at) "
                                                "VALUES ('00000000-0000-4000-8000-000000000003', '00000000-0000-4000-8000-999999999999', "
                                                "'Plan', '', 'planned', '2026-01-01T00:00:00Z', '2026-01-01T00:00:00Z')")));

        // Template checklists cannot be linked to goals/plans.
        QSqlQuery badTemplate(db.handle());
        QVERIFY(!badTemplate.exec(QStringLiteral("INSERT INTO checklists (id, kind, goal_id, plan_id, title, description, created_at, updated_at) "
                                                 "VALUES ('00000000-0000-4000-8000-000000000004', 'template', "
                                                 "'00000000-0000-4000-8000-999999999999', NULL, 'Template', '', "
                                                 "'2026-01-01T00:00:00Z', '2026-01-01T00:00:00Z')")));
    }

    // A newer schema version is rejected instead of being silently modified.
    {
        Database future(path);
        QSqlQuery q(QSqlDatabase::database(QStringLiteral("unused"), false));
        Q_UNUSED(q);
    }
    {
        // Open raw connection through a different file to flip user_version.
        QTemporaryDir futureDir;
        const QString futurePath = futureDir.filePath(QStringLiteral("future.db"));
        {
            const QString conn = QStringLiteral("future_setup_") + newId();
            {
                QSqlDatabase raw = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), conn);
                raw.setDatabaseName(futurePath);
                QVERIFY(raw.open());
                QSqlQuery q(raw);
                QVERIFY(q.exec(QStringLiteral("PRAGMA user_version = 99")));
                raw.close();
            }
            QSqlDatabase::removeDatabase(conn);
        }
        Database future(futurePath);
        const Status opened = future.open();
        QVERIFY(!opened.ok());
        QVERIFY(opened.error.contains(QStringLiteral("newer version")));
    }
}

void BackendTests::goalsCrudAndProgress()
{
    Fixture f;
    QVERIFY(f.open());
    GoalService service(f.db, f.clock);

    GoalInput input = goalInput(QStringLiteral("  Run a half marathon  "));
    input.targetDate = QDate(2026, 6, 1);
    const auto created = service.create(input);
    QVERIFY2(created.ok(), qPrintable(created.error));
    const Id goalId = created.value;
    QVERIFY(validation::isUuid(goalId));

    const auto found = service.find(goalId);
    QVERIFY(found.ok() && found.value.has_value());
    QCOMPARE(found.value->title, QStringLiteral("Run a half marathon"));
    QCOMPARE(found.value->status, GoalStatus::Active);
    QCOMPARE(found.value->targetDate, std::optional<QDate>(QDate(2026, 6, 1)));
    QCOMPARE(found.value->createdAt, f.clock.nowUtc());

    QVERIFY(!service.create(goalInput(QStringLiteral("   "))).ok());

    // Update trims and updates timestamp.
    f.clock.advanceSecs(60);
    input.title = QStringLiteral("Run a full marathon");
    input.status = GoalStatus::Paused;
    const Status updated = service.update(goalId, input);
    QVERIFY2(updated.ok(), qPrintable(updated.error));
    const auto afterUpdate = service.find(goalId);
    QVERIFY(afterUpdate.ok() && afterUpdate.value.has_value());
    QCOMPARE(afterUpdate.value->title, QStringLiteral("Run a full marathon"));
    QCOMPARE(afterUpdate.value->status, GoalStatus::Paused);
    QCOMPARE(afterUpdate.value->updatedAt, f.clock.nowUtc());
    QVERIFY(afterUpdate.value->updatedAt > afterUpdate.value->createdAt);

    QVERIFY(service.setStatus(goalId, GoalStatus::Achieved).ok());
    QCOMPARE(service.find(goalId).value->status, GoalStatus::Achieved);

    // Progress entries + summary.
    ProgressInput p1;
    p1.entryDate = QDate(2026, 3, 1);
    p1.summary = QStringLiteral("First run");
    p1.nextStep = QStringLiteral("Buy shoes");
    f.clock.advanceSecs(60);
    const auto e1 = service.addProgress(goalId, p1);
    QVERIFY2(e1.ok(), qPrintable(e1.error));
    ProgressInput p2;
    p2.entryDate = QDate(2026, 3, 3);
    p2.summary = QStringLiteral("Second run");
    p2.achieved = QStringLiteral("5k");
    f.clock.advanceSecs(60);
    const auto e2 = service.addProgress(goalId, p2);
    QVERIFY(e2.ok());

    ProgressInput badProgress;
    badProgress.entryDate = QDate(2026, 3, 4);
    QVERIFY(!service.addProgress(goalId, badProgress).ok());

    const auto entries = service.progressEntries(goalId);
    QVERIFY(entries.ok());
    QCOMPARE(entries.value.size(), 2);
    QCOMPARE(entries.value.first().entryDate, QDate(2026, 3, 3));
    QCOMPARE(entries.value.first().summary, QStringLiteral("Second run"));

    const auto summary = service.summary(goalId);
    QVERIFY(summary.ok());
    QCOMPARE(summary.value.progressCount, 2);
    QCOMPARE(summary.value.latestProgressDate, std::optional<QDate>(QDate(2026, 3, 3)));
    QCOMPARE(summary.value.latestSummary, QStringLiteral("Second run"));
    QCOMPARE(summary.value.plansTotal, 0);

    QVERIFY(service.removeProgress(e2.value).ok());
    QCOMPARE(service.progressEntries(goalId).value.size(), 1);

    // Deleting the goal removes its progress entries.
    QVERIFY(service.remove(goalId).ok());
    QVERIFY(!service.find(goalId).value.has_value());
    QSqlQuery count(f.db.handle());
    QVERIFY(count.exec(QStringLiteral("SELECT COUNT(*) FROM progress_entries")));
    QVERIFY(count.next());
    QCOMPARE(count.value(0).toInt(), 0);
    QVERIFY(!service.remove(goalId).ok());
}

void BackendTests::plansAndCascades()
{
    Fixture f;
    QVERIFY(f.open());
    GoalService goals(f.db, f.clock);
    PlanService plans(f.db, f.clock);
    ChecklistService checklists(f.db, f.clock);
    LibraryService library(f.db, f.clock);
    ReminderService reminders(f.db, f.clock);

    const Id goalId = goals.create(goalInput(QStringLiteral("Goal"))).value;
    const QDateTime when(QDate(2026, 3, 10), QTime(9, 0), QTimeZone::UTC);
    const Id planId = plans.create(planInput(QStringLiteral("Plan"), goalId, when)).value;

    const auto loaded = plans.find(planId);
    QVERIFY(loaded.ok() && loaded.value.has_value());
    QCOMPARE(loaded.value->goalId, std::optional<Id>(goalId));
    QCOMPARE(loaded.value->plannedForUtc, std::optional<QDateTime>(when));

    // Invalid goal link is rejected.
    PlanInput bad = planInput(QStringLiteral("Bad plan"), Id(QStringLiteral("00000000-0000-4000-8000-000000000000")));
    QVERIFY(!plans.create(bad).ok());

    // Status transition updates timestamp.
    f.clock.advanceSecs(30);
    QVERIFY(plans.setStatus(planId, PlanStatus::InProgress).ok());
    QCOMPARE(plans.find(planId).value->status, PlanStatus::InProgress);

    const Id checklistId = checklists.createActionForPlan(planId, checklistInput(QStringLiteral("Plan steps"))).value;
    const Id itemId = checklists.addItem(checklistId, QStringLiteral("Step one")).value;
    NoteInput note = noteInput(QStringLiteral("Plan note"), {QStringLiteral("plan")}, goalId);

    ReminderInput reminder = reminderInput(QStringLiteral("Plan reminder"), QDate(2026, 3, 2), QTime(9, 0));
    reminder.details.planId = planId;
    reminder.details.checklistItemId.reset();
    const Id reminderId = reminders.create(reminder).value;

    ReminderInput itemReminder = reminderInput(QStringLiteral("Item reminder"), QDate(2026, 3, 2), QTime(10, 0));
    itemReminder.details.checklistItemId = itemId;
    const Id itemReminderId = reminders.create(itemReminder).value;
    QVERIFY(!itemReminderId.isEmpty());

    // Deleting the plan cascades checklists/items, nulls reminders' plan links and unlinks item links.
    QVERIFY(plans.remove(planId).ok());
    QVERIFY(!checklists.findChecklist(checklistId).value.has_value());
    const auto planReminder = reminders.find(reminderId);
    QVERIFY(planReminder.ok() && planReminder.value.has_value());
    QVERIFY(!planReminder.value->planId.has_value());
    const auto itemReminderAfter = reminders.find(itemReminderId);
    QVERIFY(itemReminderAfter.ok() && itemReminderAfter.value.has_value());
    QVERIFY(!itemReminderAfter.value->checklistItemId.has_value());

    // Deleting the goal keeps plans but unlinks them, and removes goal action checklists.
    const Id goalChecklist = checklists.createActionForGoal(goalId, checklistInput(QStringLiteral("Goal steps"))).value;
    const Id plan2 = plans.create(planInput(QStringLiteral("Plan 2"), goalId)).value;
    NoteInput linkedNote = note;
    linkedNote.goalId = goalId;
    const Id noteId = library.createNote(linkedNote).value;
    ReminderInput goalReminder = reminderInput(QStringLiteral("Goal reminder"), QDate(2026, 3, 2), QTime(11, 0));
    goalReminder.details.goalId = goalId;
    const Id goalReminderId = reminders.create(goalReminder).value;

    QVERIFY(goals.remove(goalId).ok());
    QVERIFY(!checklists.findChecklist(goalChecklist).value.has_value());
    const auto planAfter = plans.find(plan2);
    QVERIFY(planAfter.ok() && planAfter.value.has_value());
    QVERIFY(!planAfter.value->goalId.has_value());
    const auto noteAfter = library.findNote(noteId);
    QVERIFY(noteAfter.ok() && noteAfter.value.has_value());
    QVERIFY(!noteAfter.value->goalId.has_value());
    const auto reminderAfter = reminders.find(goalReminderId);
    QVERIFY(reminderAfter.ok() && reminderAfter.value.has_value());
    QVERIFY(!reminderAfter.value->goalId.has_value());
}

void BackendTests::checklistsTemplatesAndCopy()
{
    Fixture f;
    QVERIFY(f.open());
    GoalService goals(f.db, f.clock);
    PlanService plans(f.db, f.clock);
    ChecklistService service(f.db, f.clock);

    const Id goalId = goals.create(goalInput(QStringLiteral("Goal"))).value;
    const Id planId = plans.create(planInput(QStringLiteral("Plan"))).value;

    const auto templateId = service.createTemplate(
        checklistInput(QStringLiteral("Trip packing"), {QStringLiteral("Travel"), QStringLiteral("#travel"), QStringLiteral("  Checklist ")}),
        {QStringLiteral("Passport"), QStringLiteral("Chargers"), QStringLiteral("Meds")});
    QVERIFY2(templateId.ok(), qPrintable(templateId.error));
    const auto found = service.findChecklist(templateId.value);
    QVERIFY(found.ok() && found.value.has_value());
    QCOMPARE(found.value->kind, ChecklistKind::Template);
    QCOMPARE(found.value->tags, QStringList({QStringLiteral("checklist"), QStringLiteral("travel")}));

    auto items = service.items(templateId.value);
    QVERIFY(items.ok());
    QCOMPARE(items.value.size(), 3);
    QCOMPARE(items.value.at(0).text, QStringLiteral("Passport"));
    QCOMPARE(items.value.at(0).position, 0);
    QCOMPARE(items.value.at(2).position, 2);

    // Reorder and check bounds are no-ops.
    QVERIFY(service.moveItem(items.value.at(0).id, 1).ok());
    items = service.items(templateId.value);
    QCOMPARE(items.value.at(0).text, QStringLiteral("Chargers"));
    QCOMPARE(items.value.at(1).text, QStringLiteral("Passport"));
    QVERIFY(service.moveItem(items.value.at(0).id, -1).ok());
    QCOMPARE(service.items(templateId.value).value.at(0).text, QStringLiteral("Chargers"));
    QVERIFY(service.moveItem(items.value.at(0).id, 1).ok());
    QCOMPARE(service.items(templateId.value).value.at(0).text, QStringLiteral("Passport"));

    // Template validation.
    QVERIFY(!service.createTemplate(checklistInput(QStringLiteral("Bad")), {QStringLiteral("  ")}).ok());
    QVERIFY(!service.createTemplate(checklistInput(QStringLiteral("Bad")), {QStringLiteral("ok"),
                                                                                QString(validation::kMaxChecklistItemLength + 1, QLatin1Char('x'))}).ok());
    const Id goalChecklist = service.createActionForGoal(goalId, checklistInput(QStringLiteral("Goal action"))).value;
    QVERIFY(!service.createTemplate(checklistInput(QStringLiteral("Bad tags"), {QStringLiteral("bad!")}), {}).ok());

    // Copy template to goal and plan: independent copies, checklists reset to undone.
    const Id goalCopy = service.copyTemplateToGoal(templateId.value, goalId).value;
    const Id planCopy = service.copyTemplateToPlan(templateId.value, planId).value;
    auto goalItems = service.items(goalCopy).value;
    QCOMPARE(goalItems.size(), 3);
    QVERIFY(!goalItems.at(0).done);
    QVERIFY(service.setItemDone(goalItems.at(0).id, true).ok());
    QVERIFY(service.items(goalCopy).value.at(0).done);
    QVERIFY(!service.items(planCopy).value.at(0).done);
    QVERIFY(!service.items(templateId.value).value.at(0).done);
    QVERIFY(service.findChecklist(goalCopy).value->goalId == goalId);
    QVERIFY(service.findChecklist(planCopy).value->planId == planId);
    QCOMPARE(service.listForGoal(goalId).value.size(), 2);
    QCOMPARE(service.listForPlan(planId).value.size(), 1);
    QCOMPARE(service.listAllChecklists().value.size(), 4);
    QCOMPARE(service.listTemplates().value.size(), 1);

    // Add/update/remove items keeps positions contiguous.
    const Id added = service.addItem(goalCopy, QStringLiteral("  Snacks  ")).value;
    QCOMPARE(service.items(goalCopy).value.size(), 4);
    QVERIFY(service.updateItemText(added, QStringLiteral("Trail mix")).ok());
    QCOMPARE(service.items(goalCopy).value.last().text, QStringLiteral("Trail mix"));
    QVERIFY(service.removeItem(goalItems.at(0).id).ok());
    goalItems = service.items(goalCopy).value;
    QCOMPARE(goalItems.size(), 3);
    for (int i = 0; i < goalItems.size(); ++i) QCOMPARE(goalItems.at(i).position, i);

    // Duplicate template.
    const auto duplicate = service.duplicateTemplate(templateId.value);
    QVERIFY(duplicate.ok());
    const auto dupChecklist = service.findChecklist(duplicate.value);
    QVERIFY(dupChecklist.ok() && dupChecklist.value.has_value());
    QVERIFY(dupChecklist.value->title.startsWith(QStringLiteral("Trip packing")));
    QVERIFY(dupChecklist.value->title.contains(QStringLiteral("copy")));
    QCOMPARE(service.items(duplicate.value).value.size(), 3);
    QVERIFY(!service.duplicateTemplate(goalCopy).ok());

    // Update template replaces steps and tags.
    const Status templateUpdated = service.updateTemplate(templateId.value,
        checklistInput(QStringLiteral("Packing v2"), {QStringLiteral("v2")}),
        {QStringLiteral("One"), QStringLiteral("Two")});
    QVERIFY(templateUpdated.ok());
    QCOMPARE(service.items(templateId.value).value.size(), 2);
    QCOMPARE(service.findChecklist(templateId.value).value->tags, QStringList({QStringLiteral("v2")}));
    QVERIFY(!service.updateAction(templateId.value, checklistInput(QStringLiteral("nope"))).ok());
    QVERIFY(!service.updateTemplate(goalCopy, checklistInput(QStringLiteral("nope")), {}).ok());

    // Removing checklist removes its items.
    QVERIFY(service.removeChecklist(goalCopy).ok());
    QVERIFY(service.items(goalCopy).value.isEmpty());
    QVERIFY(!service.copyTemplateToGoal(goalCopy, goalId).ok());
    QVERIFY(!service.copyTemplateToGoal(templateId.value, Id(QStringLiteral("00000000-0000-4000-8000-000000000000"))).ok());
}

void BackendTests::notesSearchAndTags()
{
    Fixture f;
    QVERIFY(f.open());
    GoalService goals(f.db, f.clock);
    LibraryService library(f.db, f.clock);
    const Id goalId = goals.create(goalInput(QStringLiteral("Goal"))).value;

    const auto n1 = library.createNote(noteInput(QStringLiteral("Rust ownership"), {QStringLiteral("Rust"), QStringLiteral("learning")}, goalId));
    QVERIFY(n1.ok());
    f.clock.advanceSecs(10);
    const auto n2 = library.createNote(noteInput(QStringLiteral("Bread recipe"), {QStringLiteral("Cooking")}));
    QVERIFY(n2.ok());
    NoteInput n3 = noteInput(QStringLiteral("Qt notes"), {QStringLiteral("rust"), QStringLiteral("Qt")});
    n3.bodyMarkdown = QStringLiteral("Signals and slots; ownership of QObject.");
    const auto n3id = library.createNote(n3);
    QVERIFY(n3id.ok());

    const auto notes = library.listNotes();
    QVERIFY(notes.ok());
    QCOMPARE(notes.value.size(), 3);

    const auto rust = library.searchNotes(QStringLiteral("rust"), {});
    QVERIFY(rust.ok());
    QCOMPARE(rust.value.size(), 1);
    QCOMPARE(rust.value.first().title, QStringLiteral("Rust ownership"));

    const auto ownership = library.searchNotes(QStringLiteral("OWNERSHIP"), {});
    QVERIFY(ownership.ok());
    QCOMPARE(ownership.value.size(), 2);

    const auto bothTags = library.searchNotes(QString(), {QStringLiteral("rust"), QStringLiteral("qt")});
    QVERIFY(bothTags.ok());
    QCOMPARE(bothTags.value.size(), 1);
    QCOMPARE(bothTags.value.first().title, QStringLiteral("Qt notes"));

    const auto allTags = library.allNoteTags();
    QVERIFY(allTags.ok());
    QCOMPARE(allTags.value, QStringList({QStringLiteral("cooking"), QStringLiteral("learning"),
                                         QStringLiteral("qt"), QStringLiteral("rust")}));

    // Update changes tags, timestamp and goal link.
    f.clock.advanceSecs(10);
    NoteInput edit = noteInput(QStringLiteral("Bread recipe"), {QStringLiteral("Baking")}, goalId);
    edit.bodyMarkdown = QStringLiteral("Flour, water, salt, yeast.");
    const Status updated = library.updateNote(n2.value, edit);
    QVERIFY2(updated.ok(), qPrintable(updated.error));
    const auto updatedNote = library.findNote(n2.value).value;
    QVERIFY(updatedNote.has_value());
    QCOMPARE(updatedNote->tags, QStringList({QStringLiteral("baking")}));
    QVERIFY(updatedNote->goalId == goalId);
    QCOMPARE(library.searchNotes(QStringLiteral("cooking"), {}).value.size(), 0);
    QCOMPARE(library.searchNotes(QStringLiteral("yeast"), {}).value.size(), 1);

    QVERIFY(!library.createNote(noteInput(QStringLiteral(""), {})).ok());
    NoteInput bad = noteInput(QStringLiteral("Bad"), {QStringLiteral("no good!")});
    QVERIFY(!library.createNote(bad).ok());
    NoteInput badLink = noteInput(QStringLiteral("Bad link"), {}, Id(QStringLiteral("00000000-0000-4000-8000-000000000000")));
    QVERIFY(!library.createNote(badLink).ok());

    QVERIFY(library.removeNote(n1.value).ok());
    QVERIFY(!library.findNote(n1.value).value.has_value());
    QCOMPARE(library.listNotes().value.size(), 2);
    QVERIFY(!library.removeNote(n1.value).ok());
}

void BackendTests::remindersLifecycleAndRecurrence()
{
    Fixture f;
    QVERIFY(f.open());
    f.clock.set(QDateTime(QDate(2026, 3, 1), QTime(12, 0), QTimeZone::UTC));
    ReminderService service(f.db, f.clock);

    // One-time reminder in a DST-observing zone: 2026-03-02 09:00 EST = 14:00 UTC.
    const auto oneTime = service.create(reminderInput(QStringLiteral("One time"), QDate(2026, 3, 2), QTime(9, 0),
                                                      QByteArrayLiteral("America/New_York")));
    QVERIFY2(oneTime.ok(), qPrintable(oneTime.error));
    auto loaded = service.find(oneTime.value).value;
    QVERIFY(loaded.has_value());
    QCOMPARE(loaded->nextFireAtUtc, QDateTime(QDate(2026, 3, 2), QTime(14, 0), QTimeZone::UTC));
    QCOMPARE(loaded->status, ReminderStatus::Scheduled);

    // Past one-time reminder is rejected.
    QVERIFY(!service.create(reminderInput(QStringLiteral("Past"), QDate(2026, 3, 1), QTime(11, 0))).ok());

    // Daily reminder whose first occurrence is later today: 08:00 EST = 13:00 UTC.
    const auto daily = service.create(reminderInput(QStringLiteral("Daily"), QDate(2026, 3, 1), QTime(8, 0),
                                                    QByteArrayLiteral("America/New_York"), Recurrence::Daily));
    QVERIFY2(daily.ok(), qPrintable(daily.error));
    QCOMPARE(service.find(daily.value).value->nextFireAtUtc, QDateTime(QDate(2026, 3, 1), QTime(13, 0), QTimeZone::UTC));

    // Daily reminder anchored earlier today rolls to tomorrow: 06:00 EST = 11:00 UTC.
    const auto earlierDaily = service.create(reminderInput(QStringLiteral("Earlier"), QDate(2026, 3, 1), QTime(6, 0),
                                                           QByteArrayLiteral("America/New_York"), Recurrence::Daily));
    QVERIFY(earlierDaily.ok());
    QCOMPARE(service.find(earlierDaily.value).value->nextFireAtUtc, QDateTime(QDate(2026, 3, 2), QTime(11, 0), QTimeZone::UTC));
    QVERIFY(service.remove(earlierDaily.value).ok());

    // Not due yet.
    QCOMPARE(service.listDue().value.size(), 0);
    QCOMPARE(service.fireDue().value.size(), 0);

    // At 13:30 UTC the daily reminder fires; the one-time reminder is not due yet.
    f.clock.set(QDateTime(QDate(2026, 3, 2), QTime(13, 30), QTimeZone::UTC));
    auto fired = service.fireDue();
    QVERIFY(fired.ok());
    QCOMPARE(fired.value.size(), 1);
    QCOMPARE(fired.value.first().id, daily.value);
    QCOMPARE(service.find(daily.value).value->status, ReminderStatus::Fired);
    QCOMPARE(service.find(daily.value).value->lastNotifiedAtUtc, std::optional<QDateTime>(f.clock.nowUtc()));
    // Firing again does not duplicate.
    QCOMPARE(service.fireDue().value.size(), 0);
    QCOMPARE(service.listDue().value.size(), 1);

    // Complete daily -> advances to 2026-03-03 08:00 EST = 13:00 UTC, status scheduled.
    QVERIFY(service.complete(daily.value).ok());
    loaded = service.find(daily.value).value;
    QCOMPARE(loaded->status, ReminderStatus::Scheduled);
    QCOMPARE(loaded->nextFireAtUtc, QDateTime(QDate(2026, 3, 3), QTime(13, 0), QTimeZone::UTC));
    QVERIFY(!loaded->lastNotifiedAtUtc.has_value());

    // One-time fires at 14:05 UTC and can be completed, but not acted on again.
    f.clock.set(QDateTime(QDate(2026, 3, 2), QTime(14, 5), QTimeZone::UTC));
    fired = service.fireDue();
    QCOMPARE(fired.value.size(), 1);
    QCOMPARE(fired.value.first().id, oneTime.value);
    QCOMPARE(service.find(oneTime.value).value->status, ReminderStatus::Fired);
    QVERIFY(service.complete(oneTime.value).ok());
    loaded = service.find(oneTime.value).value;
    QCOMPARE(loaded->status, ReminderStatus::Done);
    QVERIFY(loaded->nextFireAtUtc.isValid());
    QVERIFY(!service.complete(oneTime.value).ok());
    QVERIFY(!service.dismiss(oneTime.value).ok());
    QVERIFY(!service.snooze(oneTime.value, f.clock.nowUtc().addSecs(600)).ok());

    // Dismissing a recurring reminder advances its schedule instead of archiving it.
    QVERIFY(service.dismiss(daily.value).ok());
    loaded = service.find(daily.value).value;
    QCOMPARE(loaded->status, ReminderStatus::Scheduled);
    QCOMPARE(loaded->nextFireAtUtc, QDateTime(QDate(2026, 3, 4), QTime(13, 0), QTimeZone::UTC));

    // Snooze must be in the future; it resets last-notified but keeps the recurrence.
    QVERIFY(!service.snooze(daily.value, f.clock.nowUtc()).ok());
    QVERIFY(!service.snooze(daily.value, f.clock.nowUtc().addSecs(-1)).ok());
    const QDateTime snoozeUntil = f.clock.nowUtc().addSecs(10 * 60);
    QVERIFY(service.snooze(daily.value, snoozeUntil).ok());
    loaded = service.find(daily.value).value;
    QCOMPARE(loaded->status, ReminderStatus::Scheduled);
    QCOMPARE(loaded->nextFireAtUtc, snoozeUntil);
    QCOMPARE(loaded->recurrence, Recurrence::Daily);
    QVERIFY(!loaded->lastNotifiedAtUtc.has_value());

    // Time passes the snooze: it fires again, can be snoozed once more, then completed.
    f.clock.set(snoozeUntil.addSecs(1));
    QCOMPARE(service.fireDue().value.size(), 1);
    QCOMPARE(service.find(daily.value).value->status, ReminderStatus::Fired);
    const QDateTime secondSnooze = f.clock.nowUtc().addSecs(10 * 60);
    QVERIFY(service.snooze(daily.value, secondSnooze).ok());
    loaded = service.find(daily.value).value;
    QCOMPARE(loaded->nextFireAtUtc, secondSnooze);
    QVERIFY(service.complete(daily.value).ok());
    loaded = service.find(daily.value).value;
    QCOMPARE(loaded->status, ReminderStatus::Scheduled);
    // Recurrence is anchored to the original 08:00 America/New_York wall time, not to the snooze time.
    QCOMPARE(loaded->nextFireAtUtc, QDateTime(QDate(2026, 3, 3), QTime(13, 0), QTimeZone::UTC));

    // Editing details only preserves schedule and status.
    f.clock.set(QDateTime(QDate(2026, 3, 3), QTime(14, 0), QTimeZone::UTC));
    QCOMPARE(service.fireDue().value.size(), 1);
    const auto beforeDetails = service.find(daily.value).value;
    QCOMPARE(beforeDetails->status, ReminderStatus::Fired);
    ReminderDetailsInput newDetails = detailsInput(QStringLiteral("  Renamed  "));
    newDetails.notes = QStringLiteral("Updated notes");
    QVERIFY(service.update(daily.value, newDetails, std::nullopt).ok());
    const auto afterDetails = service.find(daily.value).value;
    QCOMPARE(afterDetails->title, QStringLiteral("Renamed"));
    QCOMPARE(afterDetails->notes, QStringLiteral("Updated notes"));
    QCOMPARE(afterDetails->nextFireAtUtc, beforeDetails->nextFireAtUtc);
    QCOMPARE(afterDetails->status, beforeDetails->status);
    QCOMPARE(afterDetails->updatedAt, f.clock.nowUtc());

    // Editing with a new schedule resets to Scheduled and requires a strictly future time.
    f.clock.set(QDateTime(QDate(2026, 3, 1), QTime(12, 0), QTimeZone::UTC));
    const Status badSchedule = service.update(daily.value, newDetails,
        scheduleInput(QDate(2026, 3, 1), QTime(11, 0), QByteArrayLiteral("UTC")));
    QVERIFY(!badSchedule.ok());
    const Status goodSchedule = service.update(daily.value, newDetails,
        scheduleInput(QDate(2026, 3, 4), QTime(10, 0), QByteArrayLiteral("UTC"), Recurrence::Weekly));
    QVERIFY2(goodSchedule.ok(), qPrintable(goodSchedule.error));
    loaded = service.find(daily.value).value;
    QCOMPARE(loaded->title, QStringLiteral("Renamed"));
    QCOMPARE(loaded->status, ReminderStatus::Scheduled);
    QCOMPARE(loaded->recurrence, Recurrence::Weekly);
    QCOMPARE(loaded->nextFireAtUtc, QDateTime(QDate(2026, 3, 4), QTime(10, 0), QTimeZone::UTC));
    QVERIFY(!loaded->lastNotifiedAtUtc.has_value());

    // Remove reminder.
    QVERIFY(service.remove(oneTime.value).ok());
    QVERIFY(!service.find(oneTime.value).value.has_value());
    QVERIFY(!service.remove(oneTime.value).ok());
}

void BackendTests::reminderValidationAndLinks()
{
    Fixture f;
    QVERIFY(f.open());
    GoalService goals(f.db, f.clock);
    PlanService plans(f.db, f.clock);
    ChecklistService checklists(f.db, f.clock);
    ReminderService reminders(f.db, f.clock);

    const Id goalId = goals.create(goalInput(QStringLiteral("Goal"))).value;
    const Id planId = plans.create(planInput(QStringLiteral("Plan"))).value;
    const Id templateId = checklists.createTemplate(checklistInput(QStringLiteral("Template")), {QStringLiteral("T")}).value;
    const Id templateItemId = checklists.items(templateId).value.first().id;
    const Id actionId = checklists.createActionForGoal(goalId, checklistInput(QStringLiteral("Action"))).value;
    const Id actionItemId = checklists.addItem(actionId, QStringLiteral("Item")).value;

    ReminderInput input = reminderInput(QStringLiteral("Linked"), QDate(2026, 3, 2), QTime(9, 0));
    input.details.goalId = goalId;
    input.details.planId = planId;
    QVERIFY(!reminders.create(input).ok()); // only one link allowed

    input.details.planId.reset();
    input.details.checklistItemId = actionItemId;
    QVERIFY(!reminders.create(input).ok()); // both goal and item

    input.details.goalId.reset();
    input.details.checklistItemId = templateItemId;
    QVERIFY(!reminders.create(input).ok()); // template item not allowed

    input.details.checklistItemId = Id(QStringLiteral("00000000-0000-4000-8000-000000000000"));
    QVERIFY(!reminders.create(input).ok()); // missing item

    input.details.checklistItemId = actionItemId;
    const auto created = reminders.create(input);
    QVERIFY2(created.ok(), qPrintable(created.error));
    QCOMPARE(reminders.find(created.value).value->checklistItemId, std::optional<Id>(actionItemId));

    QVERIFY(!reminders.find(Id(QStringLiteral("missing"))).value.has_value());
    QVERIFY(!reminders.complete(Id(QStringLiteral("missing"))).ok());
    QVERIFY(!reminders.snooze(Id(QStringLiteral("missing")), f.clock.nowUtc().addSecs(60)).ok());

    // Title validation and link validation on update.
    ReminderDetailsInput bad = detailsInput(QStringLiteral("  "));
    QVERIFY(!reminders.update(created.value, bad, std::nullopt).ok());
    ReminderDetailsInput badLink = detailsInput(QStringLiteral("Bad link"));
    badLink.planId = Id(QStringLiteral("00000000-0000-4000-8000-000000000000"));
    QVERIFY(!reminders.update(created.value, badLink, std::nullopt).ok());

    // Invalid schedule on create.
    ReminderInput invalidSchedule = reminderInput(QStringLiteral("Zone"), QDate(2026, 3, 2), QTime(9, 0), QByteArrayLiteral("Invalid/Zone"));
    QVERIFY(!reminders.create(invalidSchedule).ok());
    ReminderInput invalidTime = reminderInput(QStringLiteral("Time"), QDate(2026, 3, 2), QTime());
    QVERIFY(!reminders.create(invalidTime).ok());
}

void BackendTests::reminderSchedulerFiring()
{
    Fixture f;
    QVERIFY(f.open());
    f.clock.set(QDateTime(QDate(2026, 3, 1), QTime(12, 0), QTimeZone::UTC));
    ReminderService service(f.db, f.clock);
    RecordingNotifier notifier;
    ReminderScheduler scheduler(service, notifier);
    QSignalSpy spy(&scheduler, &ReminderScheduler::remindersChanged);

    const Id first = service.create(reminderInput(QStringLiteral("First"), QDate(2026, 3, 1), QTime(12, 5))).value;
    const Id second = service.create(reminderInput(QStringLiteral("Second"), QDate(2026, 3, 1), QTime(12, 6))).value;
    Q_UNUSED(first);

    // Nothing due yet.
    QVERIFY(scheduler.processDue(false).value.isEmpty());
    QCOMPARE(notifier.sent.size(), 0);
    QCOMPARE(spy.count(), 0);

    // Move past both due times without running the scheduler (simulating app closed).
    f.clock.set(QDateTime(QDate(2026, 3, 1), QTime(12, 10), QTimeZone::UTC));
    notifier.available = false; // Notifier failure must not lose due state.
    notifier.accept = false;
    const Result<QList<Reminder>> startup = scheduler.processDue(true);
    QVERIFY(startup.ok());
    QCOMPARE(startup.value.size(), 2);
    QCOMPARE(service.listDue().value.size(), 2);
    // Startup sends one summary notification (attempted), reminders stay fired.
    QVERIFY(notifier.sent.isEmpty());
    QCOMPARE(spy.count(), 1);

    // New due reminder fires with individual notification while app is running.
    notifier.available = true;
    notifier.accept = true;
    const Id third = service.create(reminderInput(QStringLiteral("Third"), QDate(2026, 3, 1), QTime(12, 15))).value;
    f.clock.set(QDateTime(QDate(2026, 3, 1), QTime(12, 16), QTimeZone::UTC));
    const Result<QList<Reminder>> fired = scheduler.processDue(false);
    QVERIFY(fired.ok());
    QCOMPARE(fired.value.size(), 1);
    QCOMPARE(fired.value.first().id, third);
    QCOMPARE(notifier.sent.size(), 1);
    QCOMPARE(notifier.sent.first().first, QStringLiteral("Third"));
    QCOMPARE(notifier.sent.first().second, QStringLiteral("Notes for Third"));
    QCOMPARE(spy.count(), 2);

    // Starting the scheduler after more become due summarizes fired reminders once and starts timer.
    f.clock.set(QDateTime(QDate(2026, 3, 1), QTime(13, 0), QTimeZone::UTC));
    ReminderScheduler secondScheduler(service, notifier);
    QSignalSpy spy2(&secondScheduler, &ReminderScheduler::remindersChanged);
    secondScheduler.start();
    secondScheduler.stop();
    QCOMPARE(notifier.sent.size(), 2);
    QVERIFY(notifier.sent.last().second.contains(QStringLiteral("3 reminders")));
    QCOMPARE(spy2.count(), 1);
    QVERIFY(spy2.count() >= 1);
    Q_UNUSED(second);
}

void BackendTests::todayDashboard()
{
    Fixture f;
    QVERIFY(f.open());
    // Build a fixed local "today" so the test is independent of the system timezone.
    const QDate today = QDate(2026, 5, 10);
    const QTimeZone localZone = QTimeZone::systemTimeZone();
    const auto localTime = [&](const QDate& date, const QTime& time) {
        return schedule::localToUtc(date, time, localZone).value().toUTC();
    };
    f.clock.set(localTime(today, QTime(12, 0)));

    GoalService goals(f.db, f.clock);
    PlanService plans(f.db, f.clock);
    ChecklistService checklists(f.db, f.clock);
    ReminderService reminders(f.db, f.clock);
    TodayService todayService(f.db, f.clock);

    const Id goalId = goals.create(goalInput(QStringLiteral("Goal"))).value;

    // Plans: overdue, today, upcoming; done, cancelled, no-date, and far-future are excluded from the dashboard.
    const Id overduePlan = plans.create(planInput(QStringLiteral("Overdue plan"), goalId, localTime(today.addDays(-1), QTime(9, 0)))).value;
    const Id todayPlan = plans.create(planInput(QStringLiteral("Today plan"), goalId, localTime(today, QTime(15, 0)))).value;
    const Id upcomingPlan = plans.create(planInput(QStringLiteral("Upcoming plan"), goalId, localTime(today.addDays(2), QTime(10, 0)))).value;
    plans.create(planInput(QStringLiteral("Far future"), goalId, localTime(today.addDays(20), QTime(10, 0))));
    PlanInput doneInput = planInput(QStringLiteral("Done plan"), goalId, localTime(today, QTime(10, 0)));
    doneInput.status = PlanStatus::Done;
    plans.create(doneInput);
    PlanInput cancelledInput = planInput(QStringLiteral("Cancelled plan"), goalId, localTime(today, QTime(10, 0)));
    cancelledInput.status = PlanStatus::Cancelled;
    plans.create(cancelledInput);
    plans.create(planInput(QStringLiteral("No date plan"), goalId));

    // Checklist items on overdue and today plans; done items and upcoming-plan items are excluded.
    const Id todayChecklist = checklists.createActionForPlan(todayPlan, checklistInput(QStringLiteral("Today steps"))).value;
    checklists.addItem(todayChecklist, QStringLiteral("Open step"));
    const Id doneItem = checklists.addItem(todayChecklist, QStringLiteral("Done step")).value;
    QVERIFY(checklists.setItemDone(doneItem, true).ok());
    const Id overdueChecklist = checklists.createActionForPlan(overduePlan, checklistInput(QStringLiteral("Overdue steps"))).value;
    checklists.addItem(overdueChecklist, QStringLiteral("Late step"));
    const Id upcomingChecklist = checklists.createActionForPlan(upcomingPlan, checklistInput(QStringLiteral("Future steps"))).value;
    checklists.addItem(upcomingChecklist, QStringLiteral("Future step"));

    // Reminders: one fires just after noon, one later today, one tomorrow, one beyond the horizon.
    ReminderInput dueReminder = reminderInput(QStringLiteral("Due reminder"), today, QTime(12, 5), localZone.id());
    dueReminder.details.goalId = goalId;
    const Id dueId = reminders.create(dueReminder).value;
    const Id planReminder = reminders.create(reminderInput(QStringLiteral("Plan reminder"), today, QTime(18, 0), localZone.id())).value;
    Q_UNUSED(planReminder);
    reminders.create(reminderInput(QStringLiteral("Tomorrow reminder"), today.addDays(1), QTime(9, 0), localZone.id()));
    reminders.create(reminderInput(QStringLiteral("Next week reminder"), today.addDays(9), QTime(9, 0), localZone.id()));

    f.clock.set(localTime(today, QTime(12, 6)));
    const auto fired = reminders.fireDue();
    QVERIFY(fired.ok());
    QCOMPARE(fired.value.size(), 1);
    QCOMPARE(fired.value.first().id, dueId);

    const auto result = todayService.load();
    QVERIFY2(result.ok(), qPrintable(result.error));
    const TodayData& data = result.value;
    QCOMPARE(data.localToday, today);

    QCOMPARE(data.overduePlans.size(), 1);
    QCOMPARE(data.overduePlans.first().plan.title, QStringLiteral("Overdue plan"));
    QCOMPARE(data.overduePlans.first().goalTitle, QStringLiteral("Goal"));
    QCOMPARE(data.todayPlans.size(), 1);
    QCOMPARE(data.todayPlans.first().plan.title, QStringLiteral("Today plan"));
    QCOMPARE(data.upcomingPlans.size(), 1);
    QCOMPARE(data.upcomingPlans.first().plan.title, QStringLiteral("Upcoming plan"));

    QCOMPARE(data.planChecklistItems.size(), 2);
    QStringList openSteps;
    for (const TodayChecklistItem& entry : data.planChecklistItems) {
        openSteps.append(entry.item.text);
        if (entry.item.text == QStringLiteral("Late step")) {
            QVERIFY(entry.planOverdue);
            QCOMPARE(entry.planTitle, QStringLiteral("Overdue plan"));
            QCOMPARE(entry.planId, overduePlan);
        } else {
            QCOMPARE(entry.item.text, QStringLiteral("Open step"));
            QVERIFY(!entry.planOverdue);
            QCOMPARE(entry.checklistTitle, QStringLiteral("Today steps"));
        }
    }
    QVERIFY(openSteps.contains(QStringLiteral("Open step")));
    QVERIFY(openSteps.contains(QStringLiteral("Late step")));
    QVERIFY(!openSteps.contains(QStringLiteral("Done step")));
    QVERIFY(!openSteps.contains(QStringLiteral("Future step")));

    QCOMPARE(data.dueReminders.size(), 1);
    QCOMPARE(data.dueReminders.first().reminder.title, QStringLiteral("Due reminder"));
    QCOMPARE(data.dueReminders.first().linkLabel, QStringLiteral("Goal: Goal"));
    QCOMPARE(data.todayReminders.size(), 1);
    QCOMPARE(data.todayReminders.first().reminder.title, QStringLiteral("Plan reminder"));
    QCOMPARE(data.upcomingReminders.size(), 1);
    QCOMPARE(data.upcomingReminders.first().reminder.title, QStringLiteral("Tomorrow reminder"));
}

void BackendTests::backupRoundTripAndRejections()
{
    Fixture f;
    QVERIFY(f.open());
    f.clock.set(QDateTime(QDate(2026, 3, 1), QTime(12, 0), QTimeZone::UTC));
    const RichData ids = seedRichData(f.db, f.clock);
    BackupService backup(f.db, f.clock);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString exportPath = dir.filePath(QStringLiteral("backup.json"));
    const Status exported = backup.exportToFile(exportPath);
    QVERIFY2(exported.ok(), qPrintable(exported.error));
    QVERIFY(QFileInfo::exists(exportPath));

    const Result<BackupSnapshot> original = backup.loadSnapshot();
    QVERIFY(original.ok());
    QCOMPARE(original.value.goals.size(), 1);
    QCOMPARE(original.value.plans.size(), 1);
    QCOMPARE(original.value.checklists.size(), 2);
    QCOMPARE(original.value.checklistItems.size(), 6); // 3 template + 3 copied action items
    QCOMPARE(original.value.checklistTags.size(), 2);
    QCOMPARE(original.value.notes.size(), 1);
    QCOMPARE(original.value.noteTags.size(), 2);
    QCOMPARE(original.value.progressEntries.size(), 1);
    QCOMPARE(original.value.reminders.size(), 1);

    const QJsonObject exportedJson = readJsonObject(exportPath);
    QCOMPARE(exportedJson.value(QStringLiteral("format")).toString(), QStringLiteral("orkinizer.backup"));
    QCOMPARE(exportedJson.value(QStringLiteral("version")).toInt(), BackupService::kFormatVersion);
    QVERIFY(exportedJson.value(QStringLiteral("exported_at_utc")).toString().endsWith(QLatin1Char('Z')));
    const QJsonObject data = exportedJson.value(QStringLiteral("data")).toObject();
    QVERIFY(data.contains(QStringLiteral("checklist_tags")));
    QVERIFY(data.contains(QStringLiteral("note_tags")));
    QVERIFY(data.contains(QStringLiteral("progress_entries")));
    QVERIFY(data.contains(QStringLiteral("reminders")));

    // Export validation.
    QVERIFY(!backup.exportToFile(QString()).ok());
    QVERIFY(!backup.exportToFile(dir.filePath(QStringLiteral("no/such/dir/out.json"))).ok());

    // Mutate current data, then import the export: data is replaced and a safety backup is written.
    GoalService goals(f.db, f.clock);
    QVERIFY(goals.create(goalInput(QStringLiteral("Temporary goal"))).ok());
    QVERIFY(goals.remove(ids.goalId).ok()); // cascades progress and linked checklists, unlinks plan/note/reminder
    const QString backupDir = dir.filePath(QStringLiteral("backups"));
    ImportSummary summary;
    const Status imported = backup.importFromFile(exportPath, backupDir, &summary);
    QVERIFY2(imported.ok(), qPrintable(imported.error));
    QCOMPARE(summary.goals, 1);
    QCOMPARE(summary.plans, 1);
    QCOMPARE(summary.checklists, 2);
    QCOMPARE(summary.checklistItems, original.value.checklistItems.size());
    QCOMPARE(summary.notes, 1);
    QCOMPARE(summary.progressEntries, 1);
    QCOMPARE(summary.reminders, 1);
    QVERIFY(QFileInfo::exists(summary.preImportBackupPath));
    QVERIFY(summary.preImportBackupPath.contains(QStringLiteral("pre-import-")));

    const Result<BackupSnapshot> restored = backup.loadSnapshot();
    QVERIFY(restored.ok());
    QCOMPARE(restored.value, original.value);

    // Safety backup contains the mutated data (2 goals: temporary goal after original goal deleted).
    const QJsonObject safety = readJsonObject(summary.preImportBackupPath);
    QCOMPARE(safety.value(QStringLiteral("data")).toObject().value(QStringLiteral("goals")).toArray().size(), 1);
    QCOMPARE(safety.value(QStringLiteral("data")).toObject().value(QStringLiteral("goals")).toArray().first().toObject()
                 .value(QStringLiteral("title")).toString(), QStringLiteral("Temporary goal"));

    // Importing a second time at the same clock timestamp creates a suffixed safety backup.
    ImportSummary secondSummary;
    const Status importedAgain = backup.importFromFile(exportPath, backupDir, &secondSummary);
    QVERIFY2(importedAgain.ok(), qPrintable(importedAgain.error));
    QVERIFY(secondSummary.preImportBackupPath != summary.preImportBackupPath);
    QVERIFY(QFileInfo::exists(secondSummary.preImportBackupPath));

    // Rejections leave existing data untouched and write no safety backup.
    const auto snapshotBefore = backup.loadSnapshot().value;
    const auto expectRejected = [&](const QString& name, const QByteArray& bytes) {
        const QString path = dir.filePath(name);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(bytes);
        file.close();
        const QDir backupDirInfo(backupDir);
        const QStringList before = backupDirInfo.entryList(QDir::Files);
        ImportSummary rejectedSummary;
        const Status status = backup.importFromFile(path, backupDir, &rejectedSummary);
        QVERIFY2(!status.ok(), qPrintable(name));
        QVERIFY(rejectedSummary.preImportBackupPath.isEmpty());
        QCOMPARE(backupDirInfo.entryList(QDir::Files), before);
        QCOMPARE(backup.loadSnapshot().value, snapshotBefore);
    };

    expectRejected(QStringLiteral("malformed.json"), QByteArray("{not json"));
    expectRejected(QStringLiteral("array.json"), QByteArray("[]"));

    QJsonObject wrongFormat = exportedJson;
    wrongFormat.insert(QStringLiteral("format"), QStringLiteral("something.else"));
    expectRejected(QStringLiteral("wrong-format.json"), QJsonDocument(wrongFormat).toJson());

    QJsonObject wrongVersion = exportedJson;
    wrongVersion.insert(QStringLiteral("version"), 99);
    expectRejected(QStringLiteral("wrong-version.json"), QJsonDocument(wrongVersion).toJson());

    QJsonObject nonUtc = exportedJson;
    {
        QJsonObject d = nonUtc.value(QStringLiteral("data")).toObject();
        QJsonArray goalArr = d.value(QStringLiteral("goals")).toArray();
        QJsonObject g = goalArr.first().toObject();
        g.insert(QStringLiteral("created_at"), QStringLiteral("2026-03-01T12:00:00+00:00"));
        goalArr.replace(0, g);
        d.insert(QStringLiteral("goals"), goalArr);
        nonUtc.insert(QStringLiteral("data"), d);
    }
    expectRejected(QStringLiteral("non-z.json"), QJsonDocument(nonUtc).toJson());

    QJsonObject duplicateGoal = exportedJson;
    {
        QJsonObject d = duplicateGoal.value(QStringLiteral("data")).toObject();
        QJsonArray goalArr = d.value(QStringLiteral("goals")).toArray();
        goalArr.append(goalArr.first());
        d.insert(QStringLiteral("goals"), goalArr);
        duplicateGoal.insert(QStringLiteral("data"), d);
    }
    expectRejected(QStringLiteral("duplicate-goal.json"), QJsonDocument(duplicateGoal).toJson());

    QJsonObject danglingPlan = exportedJson;
    {
        QJsonObject d = danglingPlan.value(QStringLiteral("data")).toObject();
        QJsonArray planArr = d.value(QStringLiteral("plans")).toArray();
        QJsonObject p = planArr.first().toObject();
        p.insert(QStringLiteral("goal_id"), QStringLiteral("00000000-0000-4000-8000-000000000000"));
        planArr.replace(0, p);
        d.insert(QStringLiteral("plans"), planArr);
        danglingPlan.insert(QStringLiteral("data"), d);
    }
    expectRejected(QStringLiteral("dangling-plan.json"), QJsonDocument(danglingPlan).toJson());

    QJsonObject badChecklistRef = exportedJson;
    {
        QJsonObject d = badChecklistRef.value(QStringLiteral("data")).toObject();
        QJsonArray itemArr = d.value(QStringLiteral("checklist_items")).toArray();
        QJsonObject item = itemArr.first().toObject();
        item.insert(QStringLiteral("checklist_id"), QStringLiteral("00000000-0000-4000-8000-000000000000"));
        itemArr.replace(0, item);
        d.insert(QStringLiteral("checklist_items"), itemArr);
        badChecklistRef.insert(QStringLiteral("data"), d);
    }
    expectRejected(QStringLiteral("bad-item-ref.json"), QJsonDocument(badChecklistRef).toJson());

    QJsonObject badReminder = exportedJson;
    {
        QJsonObject d = badReminder.value(QStringLiteral("data")).toObject();
        QJsonArray remArr = d.value(QStringLiteral("reminders")).toArray();
        QJsonObject r = remArr.first().toObject();
        r.insert(QStringLiteral("timezone"), QStringLiteral("Mars/Olympus"));
        remArr.replace(0, r);
        d.insert(QStringLiteral("reminders"), remArr);
        badReminder.insert(QStringLiteral("data"), d);
    }
    expectRejected(QStringLiteral("bad-reminder-zone.json"), QJsonDocument(badReminder).toJson());

    // Missing file.
    const Status missing = backup.importFromFile(dir.filePath(QStringLiteral("missing.json")), backupDir, nullptr);
    QVERIFY(!missing.ok());
    QCOMPARE(backup.loadSnapshot().value, snapshotBefore);
}

QTEST_GUILESS_MAIN(BackendTests)
#include "test_backend.moc"
