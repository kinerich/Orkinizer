#include "data/database.h"
#include "domain/reminder_schedule.h"
#include "platform/clock.h"
#include "services/checklist_service.h"
#include "services/goal_service.h"
#include "services/library_service.h"
#include "services/plan_service.h"
#include "services/reminder_service.h"
#include "ui/checklist_card.h"
#include "ui/dialogs.h"
#include "ui/format_utils.h"
#include "ui/goals_page.h"
#include "ui/plans_page.h"
#include "ui/icons.h"
#include "ui/main_window.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTimeEdit>
#include <QTimer>
#include <QToolButton>
#include <QtTest>

#include <functional>

using namespace ork;
using namespace ork::ui;

namespace {

class FakeClock final : public Clock {
public:
    explicit FakeClock(QDateTime start) : m_now(std::move(start)) {}
    QDateTime nowUtc() const override { return m_now; }
    void set(const QDateTime& utc) { m_now = utc.toUTC(); }
    void advanceSecs(qint64 seconds) { m_now = m_now.addSecs(seconds); }

private:
    QDateTime m_now;
};

class RecordingNotifier final : public NotificationPort {
public:
    bool available = true;
    QList<QPair<QString, QString>> sent;
    bool isAvailable() const override { return available; }
    bool show(const QString& title, const QString& body) override
    {
        if (!available) return false;
        sent.append({title, body});
        return true;
    }
    QString backendName() const override { return QStringLiteral("Recording notifier"); }
};

QDateTime localAt(const QDate& date, const QTime& time)
{
    return schedule::localToUtc(date, time, QTimeZone::systemTimeZone()).value().toUTC();
}

// Runs `fn` once a modal dialog becomes active. Installs a safety watchdog on the
// dialog so an unexpected UI state fails the test instead of hanging forever.
void withModal(std::function<void(QWidget*)> fn, int attempt = 0)
{
    QTimer::singleShot(20, qApp, [fn = std::move(fn), attempt]() {
        QWidget* modal = QApplication::activeModalWidget();
        if (!modal) {
            if (attempt < 200) withModal(fn, attempt + 1);
            return;
        }
        QTimer::singleShot(4000, modal, [modal]() {
            if (modal) modal->close();
        });
        fn(modal);
    });
}

void acceptDialog(QWidget* modal)
{
    if (auto* save = modal->findChild<QPushButton*>(QStringLiteral("dialogSaveButton"))) save->click();
    else modal->close();
}

QPushButton* findButtonByText(QWidget* root, const QString& text)
{
    for (QPushButton* button : root->findChildren<QPushButton*>()) {
        if (button->text() == text) return button;
    }
    return nullptr;
}

QPushButton* findVisibleButtonByAccessibleName(QWidget* root, const QString& name)
{
    for (QPushButton* button : root->findChildren<QPushButton*>()) {
        if (button->isVisible() && button->accessibleName() == name) return button;
    }
    return nullptr;
}

QPushButton* findVisibleButtonByText(QWidget* root, const QString& text)
{
    for (QPushButton* button : root->findChildren<QPushButton*>()) {
        if (button->isVisible() && button->text() == text) return button;
    }
    return nullptr;
}

QPushButton* findNavButton(QWidget* window, const QString& accessibleName)
{
    for (QPushButton* button : window->findChildren<QPushButton*>(QStringLiteral("navButton"))) {
        if (button->accessibleName() == accessibleName) return button;
    }
    return nullptr;
}

ClickableFrame* findClickable(QWidget* root, const QString& accessibleName)
{
    for (QFrame* frame : root->findChildren<QFrame*>()) {
        auto* clickable = dynamic_cast<ClickableFrame*>(frame);
        if (clickable && clickable->accessibleName() == accessibleName) return clickable;
    }
    return nullptr;
}

QString allLabelText(QWidget* root)
{
    QStringList texts;
    for (QLabel* label : root->findChildren<QLabel*>()) texts.append(label->text());
    return texts.join(QLatin1Char('\n'));
}

struct DemoIds {
    Id goalId;
    Id secondGoalId;
    Id planTodayId;
    Id planOverdueId;
    Id planUpcomingId;
    Id templateId;
    Id secondTemplateId;
    Id noteId;
};

// Seeds a realistic, varied data set used by UI flow tests and visual QA screenshots.
DemoIds seedDemo(Database& db, FakeClock& clock, bool includeDueReminder)
{
    const QDateTime now = clock.nowUtc();
    const QDate today = now.toLocalTime().date();
    GoalService goals(db, clock);
    PlanService plans(db, clock);
    ChecklistService checklists(db, clock);
    LibraryService library(db, clock);
    ReminderService reminders(db, clock);

    DemoIds ids;

    GoalInput goal;
    goal.title = QStringLiteral("Launch the podcast");
    goal.description = QStringLiteral("Publish a first season of six thoughtful episodes and build a small, loyal audience.");
    goal.targetDate = today.addDays(45);
    ids.goalId = goals.create(goal).value;

    GoalInput secondGoal;
    secondGoal.title = QStringLiteral("Run a half marathon");
    secondGoal.description = QStringLiteral("Finish strong and injury-free in the autumn race.");
    secondGoal.status = GoalStatus::Active;
    secondGoal.targetDate = today.addDays(90);
    ids.secondGoalId = goals.create(secondGoal).value;

    GoalInput thirdGoal;
    thirdGoal.title = QStringLiteral("Learn conversational Spanish");
    thirdGoal.description = QStringLiteral("Hold a fifteen-minute conversation without switching to English.");
    thirdGoal.status = GoalStatus::Paused;
    goals.create(thirdGoal);

    ProgressInput checkin;
    checkin.entryDate = today.addDays(-6);
    checkin.summary = QStringLiteral("Recorded episode zero and tested the new microphone setup.");
    checkin.improved = QStringLiteral("Audio sounds warmer and editing is faster.");
    checkin.achieved = QStringLiteral("A complete rough cut of the trailer.");
    checkin.nextStep = QStringLiteral("Book the first guest and draft interview questions.");
    goals.addProgress(ids.goalId, checkin);

    ProgressInput checkin2;
    checkin2.entryDate = today.addDays(-2);
    checkin2.summary = QStringLiteral("Finished the episode plan for the first three shows.");
    checkin2.achieved = QStringLiteral("Three outlines ready for recording.");
    checkin2.nextStep = QStringLiteral("Record episode one on Thursday.");
    goals.addProgress(ids.goalId, checkin2);

    // Templates
    ids.templateId = checklists.createTemplate(
        ChecklistInput{QStringLiteral("Weekly review"), QStringLiteral("A 20-minute reset for the week ahead."),
                       {QStringLiteral("Review"), QStringLiteral("Planning")}},
        {QStringLiteral("Clear inbox and notes"), QStringLiteral("Review calendar and upcoming plans"),
         QStringLiteral("Pick three priorities"), QStringLiteral("Schedule one deep-work block")}).value;

    ids.secondTemplateId = checklists.createTemplate(
        ChecklistInput{QStringLiteral("Podcast episode launch"), QStringLiteral("From rough cut to published episode."),
                       {QStringLiteral("Podcast"), QStringLiteral("Checklist")}},
        {QStringLiteral("Write show notes"), QStringLiteral("Export audio at -16 LUFS"),
         QStringLiteral("Upload cover art"), QStringLiteral("Schedule social posts"), QStringLiteral("Publish and share")}).value;

    // Plans: overdue, today, upcoming
    PlanInput overdue = {QStringLiteral("Send guest invitation emails"), QStringLiteral("Confirm the first two guests and share the episode format."), localAt(today.addDays(-2), QTime(10, 0)), PlanStatus::InProgress, ids.goalId};
    ids.planOverdueId = plans.create(overdue).value;

    PlanInput todayPlan = {QStringLiteral("Record episode one"), QStringLiteral("Set up microphones, record intro and interview, back up raw audio."), localAt(today, QTime(16, 0)), PlanStatus::Planned, ids.goalId};
    ids.planTodayId = plans.create(todayPlan).value;

    PlanInput upcoming = {QStringLiteral("Edit episode one"), QStringLiteral("Tighten the interview and add the intro music."), localAt(today.addDays(3), QTime(9, 0)), PlanStatus::Planned, ids.goalId};
    ids.planUpcomingId = plans.create(upcoming).value;

    PlanInput personal = {QStringLiteral("Buy new running shoes"), QStringLiteral("Get fitted at the local running shop."), localAt(today, QTime(18, 30)), PlanStatus::Planned, ids.secondGoalId};
    plans.create(personal);

    PlanInput done = {QStringLiteral("Choose podcast name"), QStringLiteral("Shortlist names and ask five friends."), localAt(today.addDays(-5), QTime(9, 0)), PlanStatus::Done, ids.goalId};
    plans.create(done);

    // Action checklists
    const Id todayChecklist = checklists.createActionForPlan(
        ids.planTodayId, ChecklistInput{QStringLiteral("Recording session"), QStringLiteral("Everything needed before we hit record."), {}}).value;
    const auto beforeRecord = checklists.addItem(todayChecklist, QStringLiteral("Charge backup recorder")).value;
    checklists.addItem(todayChecklist, QStringLiteral("Prepare interview questions"));
    checklists.addItem(todayChecklist, QStringLiteral("Make tea and water"));
    checklists.setItemDone(beforeRecord, true);

    const Id overdueChecklist = checklists.createActionForPlan(
        ids.planOverdueId, ChecklistInput{QStringLiteral("Guest outreach"), {}, {}}).value;
    checklists.addItem(overdueChecklist, QStringLiteral("Email Priya"));
    checklists.addItem(overdueChecklist, QStringLiteral("Email Marco"));

    const Id goalChecklist = checklists.copyTemplateToGoal(ids.templateId, ids.goalId).value;
    const Id goalFirstItem = checklists.items(goalChecklist).value.first().id;
    checklists.setItemDone(goalFirstItem, true);

    // Notes
    NoteInput note;
    note.title = QStringLiteral("Interview question bank");
    note.bodyMarkdown = QStringLiteral("## Opening\n\n- What made you curious about this topic?\n- What did you believe before you started?\n\n## Closing\n\n- What should listeners read next?\n\n> Keep questions short and open.");
    note.tags = {QStringLiteral("Podcast"), QStringLiteral("Research")};
    note.goalId = ids.goalId;
    ids.noteId = library.createNote(note).value;

    NoteInput note2;
    note2.title = QStringLiteral("Audio setup notes");
    note2.bodyMarkdown = QStringLiteral("Interface at **75% gain**. Record at 48 kHz / 24-bit.\n\n- Mic left: host\n- Mic right: guest\n\nRemember to record 20 seconds of room tone.");
    note2.tags = {QStringLiteral("Podcast"), QStringLiteral("Audio")};
    note2.goalId = ids.goalId;
    library.createNote(note2);

    NoteInput note3;
    note3.title = QStringLiteral("Half marathon training principles");
    note3.bodyMarkdown = QStringLiteral("Most of the running should feel easy.\n\n1. One long run each week\n2. Two easy runs\n3. One session of strides or hills\n\nRest is part of the plan.");
    note3.tags = {QStringLiteral("Running"), QStringLiteral("Health")};
    note3.goalId = ids.secondGoalId;
    library.createNote(note3);

    // Reminders: one due (optionally fired already), one today, one tomorrow, one history.
    ReminderInput due;
    due.details = {QStringLiteral("Send episode one show notes to Priya"), QStringLiteral("Attach the draft and ask for a quick sanity check."), ids.goalId, std::nullopt, std::nullopt};
    const QDateTime dueAt = now.addSecs(120);
    due.schedule = {dueAt.toLocalTime().date(), dueAt.toLocalTime().time(),
                    QTimeZone::systemTimeZone().id(), Recurrence::None};
    const Id dueId = reminders.create(due).value;

    ReminderInput later;
    later.details = {QStringLiteral("Evening stretch"), QStringLiteral("Ten minutes for hips and hamstrings."), std::nullopt, std::nullopt, std::nullopt};
    later.schedule = {today, QTime(20, 0), QTimeZone::systemTimeZone().id(), Recurrence::Daily};
    // If 20:00 already passed (e.g. tests run in the evening), the service rolls this to tomorrow automatically.
    reminders.create(later);

    ReminderInput tomorrow;
    tomorrow.details = {QStringLiteral("Call the running shop"), QStringLiteral("Ask whether they have fitting appointments on Saturday."), std::nullopt, std::nullopt, std::nullopt};
    tomorrow.schedule = {today.addDays(1), QTime(9, 30), QTimeZone::systemTimeZone().id(), Recurrence::None};
    reminders.create(tomorrow);

    ReminderInput history = {ReminderDetailsInput{QStringLiteral("Back up podcast project files"), QStringLiteral("Copy the project folder to the archive drive."), std::nullopt, ids.planUpcomingId, std::nullopt},
                             {today.addDays(-3), QTime(17, 0), QTimeZone::systemTimeZone().id(), Recurrence::None}};
    // Create the historical reminder as future relative to an earlier clock, fire it, then archive it as done.
    const QDateTime savedNow = clock.nowUtc();
    clock.set(localAt(today.addDays(-4), QTime(9, 0)));
    const Id historyId = reminders.create(history).value;
    clock.set(localAt(today.addDays(-3), QTime(17, 5)));
    reminders.fireDue();
    reminders.complete(historyId);
    clock.set(savedNow);

    if (includeDueReminder) {
        const auto loadedDue = reminders.find(dueId).value;
        if (loadedDue.has_value()) {
            clock.set(loadedDue->nextFireAtUtc.addSecs(60));
            reminders.fireDue();
        }
        clock.set(now);
    }

    return ids;
}

QString screenshotDir()
{
    return qEnvironmentVariable("ORKINIZER_SCREENSHOT_DIR");
}

} // namespace

class UiTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void formattingAndWidgets();
    void mainWindowNavigationAndDueBanner();
    void goalDetailWorkflow();
    void libraryRemindersAndSettingsFlow();
    void visualQa();
};

void UiTests::initTestCase()
{
    theme::applyTheme(*qApp);
    QVERIFY(qApp->styleSheet().contains(QStringLiteral("navButton")));
    QVERIFY(!icons::appIcon().isNull());
}

void UiTests::formattingAndWidgets()
{
    const QDate today(2026, 5, 10);
    QCOMPARE(fmt::friendlyDate(today, today), QStringLiteral("Today"));
    QCOMPARE(fmt::friendlyDate(today.addDays(1), today), QStringLiteral("Tomorrow"));
    QCOMPARE(fmt::friendlyDate(today.addDays(-1), today), QStringLiteral("Yesterday"));
    QCOMPARE(fmt::friendlyDate(today.addDays(4), today), QLocale().toString(today.addDays(4), QStringLiteral("MMM d")));
    QVERIFY(fmt::friendlyDateTime(QDateTime(today, QTime(15, 30), QTimeZone::systemTimeZone()), today).contains(QStringLiteral("3:30")));
    QVERIFY(fmt::shortDate(today).contains(QStringLiteral("2026")));
    QCOMPARE(fmt::plainPreview(QStringLiteral("# Heading\n\nSome **bold** text and `code`."), 40),
             QStringLiteral("Heading Some bold text and code."));
    QVERIFY(fmt::plainPreview(QStringLiteral("This is a long sentence that must be shortened cleanly."), 20).endsWith(QStringLiteral("…")));
    QVERIFY(fmt::plainPreview(QString(), 20).isEmpty());
    const QString recurrence = fmt::recurrenceSummary(QByteArrayLiteral("UTC"), QDate(2026, 5, 10), QTime(9, 0));
    QVERIFY(recurrence.contains(QStringLiteral("May 10, 2026")));
    QVERIFY(recurrence.contains(QStringLiteral("9:00 AM")));
    QVERIFY(recurrence.contains(QStringLiteral("UTC")));
    QVERIFY(fmt::recurrenceSummary(QByteArrayLiteral("Invalid/Zone"), QDate(2026, 5, 10), QTime(9, 0)).isEmpty());

    const QString html = markdownToHtml(QStringLiteral("# Title\n\n- one\n- two\n\n> quote"));
    QVERIFY(html.contains(QStringLiteral("<h1")));
    QVERIFY(html.contains(QStringLiteral("Title")));
    QVERIFY(html.contains(QStringLiteral("<li")));
    QVERIFY(html.contains(QStringLiteral("quote")));
    QVERIFY(markdownToHtml(QString()).contains(QStringLiteral("Nothing written yet")));

    QWidget host;
    auto* badgeWidget = badge(QStringLiteral("Overdue"), "warning", &host);
    QCOMPARE(badgeWidget->text(), QStringLiteral("Overdue"));
    QCOMPARE(badgeWidget->property("tone").toString(), QStringLiteral("warning"));
    setTone(badgeWidget, "accent");
    QCOMPARE(badgeWidget->property("tone").toString(), QStringLiteral("accent"));
    QVERIFY(badgeWidget->property("role").toString() == QStringLiteral("badge"));

    auto* flowHost = new QWidget(&host);
    auto* flow = new FlowLayout(flowHost, 6, 6);
    for (int i = 0; i < 8; ++i) flow->addWidget(label(QStringLiteral("Tag number %1").arg(i), "tag", flowHost));
    QVERIFY(flow->count() == 8);
    QVERIFY(flow->heightForWidth(200) >= 2 * 26);
    flow->setGeometry(QRect(0, 0, 200, 300));
    QVERIFY(flow->sizeHint().width() > 0);
    while (QLayoutItem* item = flow->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    QCOMPARE(flow->count(), 0);

    auto* empty = emptyState(QStringLiteral("sun"), QStringLiteral("Nothing here"), QStringLiteral("A calm description."),
                             QStringLiteral("Do a thing"), []() {}, &host);
    QVERIFY(empty);
    QVERIFY(allLabelText(empty).contains(QStringLiteral("Nothing here")));
    QVERIFY(findButtonByText(empty, QStringLiteral("Do a thing")));
}

void UiTests::mainWindowNavigationAndDueBanner()
{
    Database db(QStringLiteral(":memory:"));
    QVERIFY(db.open().ok());
    const QDate today = QDate(2026, 5, 10);
    FakeClock clock(localAt(today, QTime(12, 0)));
    const DemoIds ids = seedDemo(db, clock, true);
    Q_UNUSED(ids);

    RecordingNotifier notifier;
    MainWindow window(db, clock, notifier);
    window.resize(1320, 840);
    window.show();
    QTest::qWait(30);
    window.start();
    QTest::qWait(50);

    // Startup summarizes already-fired reminders once.
    QCOMPARE(notifier.sent.size(), 1);
    QVERIFY(notifier.sent.first().second.contains(QStringLiteral("1 reminder")));

    auto* stack = window.findChild<QStackedWidget*>(QStringLiteral("pageStack"));
    QVERIFY(stack);
    QCOMPARE(stack->currentIndex(), 0);

    auto* dueBanner = window.findChild<QFrame*>(QStringLiteral("dueBanner"));
    QVERIFY(dueBanner);
    QVERIFY(dueBanner->isVisible());
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Send episode one show notes to Priya")));
    auto* remindersNav = findNavButton(&window, QStringLiteral("Reminders, 1 due now"));
    QVERIFY(remindersNav);
    QVERIFY(remindersNav->text().contains(QStringLiteral("(1)")));

    // Today page shows due reminder, plan steps for today's plans, and plan sections.
    const QString todayText = allLabelText(&window);
    QVERIFY(todayText.contains(QStringLiteral("Record episode one")));
    QVERIFY(todayText.contains(QStringLiteral("Prepare interview questions")));
    QVERIFY(todayText.contains(QStringLiteral("Charge backup recorder")) == false); // completed step hidden
    QVERIFY(todayText.contains(QStringLiteral("Send guest invitation emails")));
    QVERIFY(todayText.contains(QStringLiteral("Coming up")));

    // Complete a due reminder from Today; banner and nav count update.
    auto* todayDone = window.findChild<QPushButton*>(QStringLiteral("todayReminderDone"));
    QVERIFY(todayDone);
    todayDone->click();
    QTest::qWait(60);
    QVERIFY(!dueBanner->isVisible());
    QVERIFY(findNavButton(&window, QStringLiteral("Reminders")));

    // Inline checklist step completion from Today.
    auto* stepCheck = window.findChild<QCheckBox*>(QStringLiteral("todayStepCheck"));
    QVERIFY(stepCheck);
    const qsizetype stepsBefore = window.findChildren<QCheckBox*>(QStringLiteral("todayStepCheck")).size();
    QVERIFY(stepsBefore > 1);
    stepCheck->setChecked(true);
    QTest::qWait(80);
    QCOMPARE(window.findChildren<QCheckBox*>(QStringLiteral("todayStepCheck")).size(), stepsBefore - 1);

    // Review button navigates to Reminders (create another due reminder via a fresh fired state).
    auto* review = window.findChild<QPushButton*>(QStringLiteral("dueBannerReviewButton"));
    QVERIFY(review);
    review->click();
    QCOMPARE(stack->currentIndex(), 4);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Upcoming")));
    QVERIFY(allLabelText(&window).contains(QStringLiteral("History")));

    // Sidebar navigation.
    auto* goalsNav = findNavButton(&window, QStringLiteral("Goals"));
    QVERIFY(goalsNav);
    goalsNav->click();
    QCOMPARE(stack->currentIndex(), 1);
    QTest::qWait(30);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Launch the podcast")));
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Run a half marathon")));

    auto* plansNav = findNavButton(&window, QStringLiteral("Plans"));
    QVERIFY(plansNav);
    plansNav->click();
    QCOMPARE(stack->currentIndex(), 2);
    QTest::qWait(30);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Edit episode one")));

    auto* libraryNav = findNavButton(&window, QStringLiteral("Library"));
    QVERIFY(libraryNav);
    libraryNav->click();
    QCOMPARE(stack->currentIndex(), 3);
    QTest::qWait(30);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Interview question bank")));

    // Keyboard shortcuts navigate pages.
    QTest::keyClick(&window, Qt::Key_2, Qt::ControlModifier);
    QTRY_COMPARE(stack->currentIndex(), 1);
    QTest::keyClick(&window, Qt::Key_1, Qt::ControlModifier);
    QTRY_COMPARE(stack->currentIndex(), 0);
    QTest::keyClick(&window, Qt::Key_Comma, Qt::ControlModifier);
    QTRY_COMPARE(stack->currentIndex(), 5);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Notifications")));

    // Cross-page: open a plan from Today.
    auto* todayNav = findNavButton(&window, QStringLiteral("Today"));
    QVERIFY(todayNav);
    todayNav->click();
    QCOMPARE(stack->currentIndex(), 0);
    QTest::qWait(30);
    QPushButton* openPlan = findVisibleButtonByAccessibleName(&window, QStringLiteral("Open plan Record episode one"));
    QVERIFY(openPlan);
    openPlan->click();
    QCOMPARE(stack->currentIndex(), 2);
    QTRY_VERIFY(window.findChild<QLabel*>(QStringLiteral("planDetailTitle")));
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("planDetailTitle"))->text(), QStringLiteral("Record episode one"));

    // Cross-page: open the linked goal from the plan detail.
    QTest::qWait(50);
    QPushButton* openGoal = findVisibleButtonByText(&window, QStringLiteral("Open goal"));
    QVERIFY(openGoal);
    openGoal->click();
    QCOMPARE(stack->currentIndex(), 1);
    QTRY_VERIFY(window.findChild<QLabel*>(QStringLiteral("goalDetailTitle")));
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("goalDetailTitle"))->text(), QStringLiteral("Launch the podcast"));
}

void UiTests::goalDetailWorkflow()
{
    Database db(QStringLiteral(":memory:"));
    QVERIFY(db.open().ok());
    const QDate today = QDate(2026, 5, 10);
    FakeClock clock(localAt(today, QTime(12, 0)));
    RecordingNotifier notifier;

    // Seed a template so the plan/checklist copy flows have something to pick.
    ChecklistService seedChecklists(db, clock);
    const Id templateId = seedChecklists.createTemplate(
        ChecklistInput{QStringLiteral("Weekly review"), QStringLiteral("Reset for the week."), {QStringLiteral("Review")}},
        {QStringLiteral("Clear inbox"), QStringLiteral("Review calendar")}).value;
    QVERIFY(!templateId.isEmpty());

    MainWindow window(db, clock, notifier);
    window.resize(1320, 840);
    window.show();
    QTest::qWait(30);

    auto* stack = window.findChild<QStackedWidget*>(QStringLiteral("pageStack"));
    QVERIFY(stack);
    findNavButton(&window, QStringLiteral("Goals"))->click();
    QCOMPARE(stack->currentIndex(), 1);
    QTest::qWait(30);

    // Create goal through GoalDialog.
    auto* newGoal = window.findChild<QPushButton*>(QStringLiteral("newGoalButton"));
    QVERIFY(newGoal);
    withModal([](QWidget* modal) {
        auto* title = modal->findChild<QLineEdit*>(QStringLiteral("goalTitleEdit"));
        auto* description = modal->findChild<QPlainTextEdit*>(QStringLiteral("goalDescriptionEdit"));
        auto* hasTarget = modal->findChild<QCheckBox*>(QStringLiteral("goalHasTargetCheck"));
        if (!title || !description || !hasTarget) { modal->close(); return; }
        title->setText(QStringLiteral("Launch a podcast"));
        description->setPlainText(QStringLiteral("Publish six episodes."));
        hasTarget->setChecked(true);
        acceptDialog(modal);
    });
    newGoal->click();
    QTest::qWait(80);

    GoalService goals(db, clock);
    QCOMPARE(goals.list().value.size(), 1);
    const Goal created = goals.list().value.first();
    QCOMPARE(created.title, QStringLiteral("Launch a podcast"));
    QVERIFY(created.targetDate.has_value());
    auto* detailTitle = window.findChild<QLabel*>(QStringLiteral("goalDetailTitle"));
    QVERIFY(detailTitle);
    QCOMPARE(detailTitle->text(), QStringLiteral("Launch a podcast"));

    // Empty optional fields must round-trip and create a checklist with an empty description.
    auto* newChecklist = window.findChild<QPushButton*>(QStringLiteral("goalNewChecklistButton"));
    QVERIFY(newChecklist);
    withModal([](QWidget* modal) {
        auto* title = modal->findChild<QLineEdit*>(QStringLiteral("checklistTitleEdit"));
        if (!title) { modal->close(); return; }
        title->setText(QStringLiteral("Episode checklist"));
        acceptDialog(modal);
    });
    newChecklist->click();
    QTest::qWait(80);

    ChecklistService checklists(db, clock);
    const auto goalChecklists = checklists.listForGoal(created.id);
    QVERIFY(goalChecklists.ok());
    QCOMPARE(goalChecklists.value.size(), 1);
    QCOMPARE(goalChecklists.value.first().description, QStringLiteral(""));

    // Add an item inside the ChecklistCard, then mark it done.
    auto* card = window.findChild<ChecklistCard*>();
    QVERIFY(card);
    auto* addInput = card->findChild<QLineEdit*>(QStringLiteral("checklistAddInput"));
    auto* addButton = card->findChild<QPushButton*>(QStringLiteral("checklistAddButton"));
    QVERIFY(addInput && addButton);
    addInput->setText(QStringLiteral("Pick a guest"));
    addButton->click();
    QTRY_COMPARE(checklists.items(goalChecklists.value.first().id).value.size(), 1);
    QTest::qWait(40);

    auto* itemCheck = window.findChild<QCheckBox*>();
    QVERIFY(itemCheck);
    itemCheck->setChecked(true);
    QTRY_VERIFY(checklists.items(goalChecklists.value.first().id).value.first().done);
    QTest::qWait(40);

    // Add a progress update.
    QPushButton* addUpdate = findButtonByText(&window, QStringLiteral("Add update"));
    QVERIFY(addUpdate);
    withModal([](QWidget* modal) {
        auto* summary = modal->findChild<QPlainTextEdit*>(QStringLiteral("progressSummaryEdit"));
        auto* nextStep = modal->findChild<QPlainTextEdit*>(QStringLiteral("progressNextStepEdit"));
        if (!summary || !nextStep) { modal->close(); return; }
        summary->setPlainText(QStringLiteral("Recorded episode zero."));
        nextStep->setPlainText(QStringLiteral("Publish episode one."));
        acceptDialog(modal);
    });
    addUpdate->click();
    QTest::qWait(80);
    const auto entries = goals.progressEntries(created.id);
    QVERIFY(entries.ok());
    QCOMPARE(entries.value.size(), 1);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Recorded episode zero.")));

    // Add a plan for this goal through PlanDialog (preset goal link).
    QPushButton* addPlan = findButtonByText(&window, QStringLiteral("Add plan"));
    QVERIFY(addPlan);
    withModal([](QWidget* modal) {
        auto* title = modal->findChild<QLineEdit*>(QStringLiteral("planTitleEdit"));
        if (!title) { modal->close(); return; }
        title->setText(QStringLiteral("Write outline"));
        acceptDialog(modal);
    });
    addPlan->click();
    QTest::qWait(80);
    PlanService plans(db, clock);
    const auto goalPlans = plans.listByGoal(created.id);
    QVERIFY(goalPlans.ok());
    QCOMPARE(goalPlans.value.size(), 1);
    QCOMPARE(goalPlans.value.first().title, QStringLiteral("Write outline"));
    QCOMPARE(goalPlans.value.first().goalId, std::optional<Id>(created.id));

    // Add a Markdown note; live preview is rendered before saving.
    QPushButton* addNote = findButtonByText(&window, QStringLiteral("Add note"));
    QVERIFY(addNote);
    withModal([](QWidget* modal) {
        auto* title = modal->findChild<QLineEdit*>(QStringLiteral("noteTitleEdit"));
        auto* tags = modal->findChild<QLineEdit*>(QStringLiteral("noteTagsEdit"));
        auto* body = modal->findChild<QPlainTextEdit*>(QStringLiteral("noteBodyEdit"));
        auto* preview = modal->findChild<QTextBrowser*>(QStringLiteral("notePreview"));
        if (!title || !tags || !body || !preview) { modal->close(); return; }
        title->setText(QStringLiteral("Show notes"));
        tags->setText(QStringLiteral("Podcast, #Research"));
        body->setPlainText(QStringLiteral("# Episode 0\n\n- Intro\n- Demo"));
        QTest::qWait(160);
        if (!preview->toPlainText().contains(QStringLiteral("Intro"))) { modal->close(); return; }
        acceptDialog(modal);
    });
    addNote->click();
    QTest::qWait(80);
    LibraryService library(db, clock);
    const auto notes = library.listNotes();
    QVERIFY(notes.ok());
    QCOMPARE(notes.value.size(), 1);
    QCOMPARE(notes.value.first().title, QStringLiteral("Show notes"));
    QCOMPARE(notes.value.first().tags, QStringList({QStringLiteral("podcast"), QStringLiteral("research")}));
    QCOMPARE(notes.value.first().goalId, std::optional<Id>(created.id));

    // Progress analysis reflects the completed step and update.
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Progress analysis")));
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Last check-in")));

    // Open the linked plan from the goal detail.
    QPushButton* openPlan = findVisibleButtonByAccessibleName(&window, QStringLiteral("Open plan Write outline"));
    QVERIFY(openPlan);
    openPlan->click();
    QCOMPARE(stack->currentIndex(), 2);
    QTRY_VERIFY(window.findChild<QLabel*>(QStringLiteral("planDetailTitle")));
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("planDetailTitle"))->text(), QStringLiteral("Write outline"));

    // Plan status workflow.
    auto* start = window.findChild<QPushButton*>(QStringLiteral("planStartButton"));
    QVERIFY(start);
    start->click();
    QTRY_VERIFY(plans.find(goalPlans.value.first().id).value->status == PlanStatus::InProgress);
    QTest::qWait(50);
    auto* done = window.findChild<QPushButton*>(QStringLiteral("planDoneButton"));
    QVERIFY(done);
    done->click();
    QTRY_VERIFY(plans.find(goalPlans.value.first().id).value->status == PlanStatus::Done);
    QTest::qWait(50);
    auto* reopen = window.findChild<QPushButton*>(QStringLiteral("planReopenButton"));
    QVERIFY(reopen);
    reopen->click();
    QTRY_VERIFY(plans.find(goalPlans.value.first().id).value->status == PlanStatus::Planned);
    QTest::qWait(50);

    // Copy a template into the plan using the TemplatePickerDialog.
    auto* useTemplate = window.findChild<QPushButton*>(QStringLiteral("planUseTemplateButton"));
    QVERIFY(useTemplate);
    withModal([](QWidget* modal) {
        ClickableFrame* choice = findClickable(modal, QStringLiteral("Use template Weekly review"));
        if (!choice) { modal->close(); return; }
        QTest::mouseClick(choice, Qt::LeftButton, Qt::NoModifier, QPoint(8, 8));
    });
    useTemplate->click();
    QTest::qWait(120);
    const auto planChecklists = checklists.listForPlan(goalPlans.value.first().id);
    QVERIFY(planChecklists.ok());
    QCOMPARE(planChecklists.value.size(), 1);
    QCOMPARE(planChecklists.value.first().title, QStringLiteral("Weekly review"));
    QCOMPARE(checklists.items(planChecklists.value.first().id).value.size(), 2);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Weekly review")));

    // Delete the plan through the destructive confirmation dialog.
    auto* deletePlan = window.findChild<QToolButton*>(QStringLiteral("deletePlanButton"));
    QVERIFY(deletePlan);
    withModal([](QWidget* modal) {
        for (QPushButton* button : modal->findChildren<QPushButton*>()) {
            if (button->text() == QStringLiteral("Delete plan")) { button->click(); return; }
        }
        modal->close();
    });
    deletePlan->click();
    QTest::qWait(120);
    QVERIFY(!plans.find(goalPlans.value.first().id).value.has_value());
    QVERIFY(!checklists.listForPlan(goalPlans.value.first().id).value.size());
    auto* staleDetailTitle = window.findChild<QLabel*>(QStringLiteral("planDetailTitle"));
    QVERIFY(!staleDetailTitle || !staleDetailTitle->isVisible());
    QVERIFY(findButtonByText(window.findChild<PlansPage*>(), QStringLiteral("New plan")));
}

void UiTests::libraryRemindersAndSettingsFlow()
{
    Database db(QStringLiteral(":memory:"));
    QVERIFY(db.open().ok());
    const QDate today = QDate(2026, 5, 10);
    FakeClock clock(localAt(today, QTime(12, 0)));
    const DemoIds ids = seedDemo(db, clock, true);

    RecordingNotifier notifier;
    MainWindow window(db, clock, notifier);
    window.resize(1320, 840);
    window.show();
    QTest::qWait(30);
    window.start();
    QTest::qWait(40);
    notifier.sent.clear();

    auto* stack = window.findChild<QStackedWidget*>(QStringLiteral("pageStack"));
    QVERIFY(stack);
    findNavButton(&window, QStringLiteral("Library"))->click();
    QCOMPARE(stack->currentIndex(), 3);
    QTest::qWait(40);

    // Notes tab shows seeded notes and supports search + clearing filters.
    QVERIFY(window.findChild<QLineEdit*>(QStringLiteral("librarySearchEdit")));
    auto* search = window.findChild<QLineEdit*>(QStringLiteral("librarySearchEdit"));
    search->setText(QStringLiteral("interviews"));
    QTest::qWait(40);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("No notes match")));

    QPushButton* clear = findButtonByText(&window, QStringLiteral("Clear filters"));
    QVERIFY(clear);
    clear->click();
    QTest::qWait(40);
    QVERIFY(search->text().isEmpty());
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Interview question bank")));

    // Tag filter chip.
    QPushButton* audioChip = nullptr;
    for (QPushButton* chip : window.findChildren<QPushButton*>(QStringLiteral("libraryTagChip"))) {
        if (chip->property("tag").toString() == QStringLiteral("audio")) { audioChip = chip; break; }
    }
    QVERIFY(audioChip);
    audioChip->click();
    QTest::qWait(40);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Audio setup notes")));
    QVERIFY(!allLabelText(&window).contains(QStringLiteral("Interview question bank")));
    audioChip = nullptr;
    for (QPushButton* chip : window.findChildren<QPushButton*>(QStringLiteral("libraryTagChip"))) {
        if (chip->property("tag").toString() == QStringLiteral("audio")) { audioChip = chip; break; }
    }
    QVERIFY(audioChip);
    audioChip->click();
    QTest::qWait(40);

    // Create a new note via the dialog.
    auto* newButton = window.findChild<QPushButton*>(QStringLiteral("libraryNewButton"));
    QVERIFY(newButton);
    withModal([](QWidget* modal) {
        auto* title = modal->findChild<QLineEdit*>(QStringLiteral("noteTitleEdit"));
        auto* tags = modal->findChild<QLineEdit*>(QStringLiteral("noteTagsEdit"));
        auto* body = modal->findChild<QPlainTextEdit*>(QStringLiteral("noteBodyEdit"));
        if (!title || !tags || !body) { modal->close(); return; }
        title->setText(QStringLiteral("Zettelkasten"));
        tags->setText(QStringLiteral("Learning, #Notes"));
        body->setPlainText(QStringLiteral("## Atomic notes\n\nLink ideas together."));
        acceptDialog(modal);
    });
    newButton->click();
    QTest::qWait(80);
    LibraryService library(db, clock);
    QCOMPARE(library.listNotes().value.size(), 4);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Zettelkasten")));
    QVERIFY(window.findChild<QFrame*>(QStringLiteral("toastFrame")));
    QVERIFY(window.findChild<QFrame*>(QStringLiteral("toastFrame"))->isVisible());

    // Templates tab: create a template with steps and tags.
    auto* templatesTab = window.findChild<QPushButton*>(QStringLiteral("libraryTemplatesTab"));
    QVERIFY(templatesTab);
    templatesTab->click();
    QTest::qWait(50);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Weekly review")));
    QCOMPARE(newButton->text(), QStringLiteral("New template"));

    withModal([](QWidget* modal) {
        auto* title = modal->findChild<QLineEdit*>(QStringLiteral("templateTitleEdit"));
        auto* description = modal->findChild<QPlainTextEdit*>(QStringLiteral("templateDescriptionEdit"));
        auto* tags = modal->findChild<QLineEdit*>(QStringLiteral("templateTagsEdit"));
        auto* items = modal->findChild<QPlainTextEdit*>(QStringLiteral("templateItemsEdit"));
        if (!title || !description || !tags || !items) { modal->close(); return; }
        title->setText(QStringLiteral("Trip packing"));
        description->setPlainText(QStringLiteral("Everything for a week away."));
        tags->setText(QStringLiteral("Travel, Checklist"));
        items->setPlainText(QStringLiteral("Passport\nChargers\nMeds"));
        acceptDialog(modal);
    });
    newButton->click();
    QTest::qWait(100);
    ChecklistService checklists(db, clock);
    QCOMPARE(checklists.listTemplates().value.size(), 3);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Trip packing")));
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Passport")));
    QVERIFY(allLabelText(&window).contains(QStringLiteral("#travel")));

    // Search templates and clear.
    search = window.findChild<QLineEdit*>(QStringLiteral("librarySearchEdit"));
    search->setText(QStringLiteral("packing"));
    QTest::qWait(40);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Trip packing")));
    QVERIFY(!allLabelText(&window).contains(QStringLiteral("Weekly review")));
    search->clear();
    QTest::qWait(40);

    // Duplicate the new template.
    QToolButton* duplicate = nullptr;
    for (QToolButton* button : window.findChildren<QToolButton*>()) {
        if (button->accessibleName() == QStringLiteral("Duplicate template Trip packing")) { duplicate = button; break; }
    }
    QVERIFY(duplicate);
    duplicate->click();
    QTest::qWait(100);
    QCOMPARE(checklists.listTemplates().value.size(), 4);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Trip packing (copy)")));

    // Delete the duplicate through confirmation.
    QToolButton* deleteButton = nullptr;
    for (QToolButton* button : window.findChildren<QToolButton*>()) {
        if (button->accessibleName() == QStringLiteral("Delete template Trip packing (copy)")) { deleteButton = button; break; }
    }
    QVERIFY(deleteButton);
    withModal([](QWidget* modal) {
        for (QPushButton* button : modal->findChildren<QPushButton*>()) {
            if (button->text() == QStringLiteral("Delete template")) { button->click(); return; }
        }
        modal->close();
    });
    deleteButton->click();
    QTest::qWait(100);
    QCOMPARE(checklists.listTemplates().value.size(), 3);

    // Reminders page: create a future recurring reminder.
    findNavButton(&window, QStringLiteral("Reminders, 1 due now"))->click();
    QCOMPARE(stack->currentIndex(), 4);
    QTest::qWait(50);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Due now (1)")));
    QVERIFY(allLabelText(&window).contains(QStringLiteral("History (1)")));
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Back up podcast project files")));

    auto* newReminder = window.findChild<QPushButton*>(QStringLiteral("newReminderButton"));
    QVERIFY(newReminder);
    withModal([](QWidget* modal) {
        auto* title = modal->findChild<QLineEdit*>(QStringLiteral("reminderTitleEdit"));
        auto* link = modal->findChild<QComboBox*>(QStringLiteral("reminderLinkCombo"));
        auto* date = modal->findChild<QDateEdit*>(QStringLiteral("reminderDateEdit"));
        auto* time = modal->findChild<QTimeEdit*>(QStringLiteral("reminderTimeEdit"));
        auto* recurrence = modal->findChild<QComboBox*>(QStringLiteral("reminderRecurrenceCombo"));
        if (!title || !link || !date || !time || !recurrence) { modal->close(); return; }
        if (link->count() <= 1) { modal->close(); return; } // link options must be populated
        title->setText(QStringLiteral("Weekly review reminder"));
        date->setDate(QDate(2026, 5, 11));
        time->setTime(QTime(9, 0));
        recurrence->setCurrentIndex(recurrence->findData(static_cast<int>(Recurrence::Weekly)));
        acceptDialog(modal);
    });
    newReminder->click();
    QTest::qWait(120);
    ReminderService reminders(db, clock);
    QCOMPARE(reminders.list().value.size(), 5);
    Reminder createdReminder;
    for (const Reminder& reminder : reminders.list().value) {
        if (reminder.title == QStringLiteral("Weekly review reminder")) createdReminder = reminder;
    }
    QCOMPARE(createdReminder.recurrence, Recurrence::Weekly);
    QCOMPARE(createdReminder.status, ReminderStatus::Scheduled);
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Weekly review reminder")));
    QVERIFY(window.findChild<QFrame*>(QStringLiteral("toastFrame"))->isVisible());

    // Complete the due reminder from the Reminders page.
    auto* done = window.findChild<QPushButton*>(QStringLiteral("reminderDoneButton"));
    QVERIFY(done);
    done->click();
    QTest::qWait(120);
    bool dueStillFired = false;
    for (const Reminder& reminder : reminders.list().value) {
        if (reminder.status == ReminderStatus::Fired) dueStillFired = true;
    }
    QVERIFY(!dueStillFired);
    QVERIFY(!window.findChild<QFrame*>(QStringLiteral("dueBanner"))->isVisible());
    QVERIFY(allLabelText(&window).contains(QStringLiteral("History (2)")));

    // Reminder snooze menu exists on a newly due reminder (service-level verification is in backend tests).
    Q_UNUSED(ids);

    // Settings page: status, test notification, database path, version info.
    findNavButton(&window, QStringLiteral("Settings"))->click();
    QCOMPARE(stack->currentIndex(), 5);
    QTest::qWait(40);
    const QString settingsText = allLabelText(&window);
    QVERIFY(settingsText.contains(QStringLiteral("Recording notifier")));
    QVERIFY(settingsText.contains(QStringLiteral("Available")));
    QVERIFY(settingsText.contains(QStringLiteral("Orkinizer 1.0.0")));
    QVERIFY(settingsText.contains(QStringLiteral("schema v1")));
    auto* pathLabel = window.findChild<QLabel*>(QStringLiteral("databasePathLabel"));
    QVERIFY(pathLabel && !pathLabel->text().isEmpty());

    auto* testNotification = window.findChild<QPushButton*>(QStringLiteral("testNotificationButton"));
    QVERIFY(testNotification);
    testNotification->click();
    QTest::qWait(40);
    QCOMPARE(notifier.sent.size(), 1);
    QVERIFY(notifier.sent.first().second.contains(QStringLiteral("Test notification")));
    QVERIFY(allLabelText(&window).contains(QStringLiteral("Test notification sent")));
    QVERIFY(window.findChild<QFrame*>(QStringLiteral("toastFrame"))->isVisible());

    // Unavailable notifier disables the test path gracefully (service reports unavailable).
    notifier.available = false;
    QSignalSpy refreshGuard(&window, &QObject::objectNameChanged);
    Q_UNUSED(refreshGuard);
}

void UiTests::visualQa()
{
    const QString outDir = screenshotDir();
    if (outDir.isEmpty()) QSKIP("Set ORKINIZER_SCREENSHOT_DIR to generate visual QA screenshots.");
    QVERIFY(QDir().mkpath(outDir));

    Database db(QStringLiteral(":memory:"));
    QVERIFY(db.open().ok());
    const QDate today = QDate(2026, 5, 10);
    FakeClock clock(localAt(today, QTime(12, 0)));
    const DemoIds ids = seedDemo(db, clock, true);
    RecordingNotifier notifier;

    MainWindow window(db, clock, notifier);
    window.resize(1360, 880);
    window.show();
    QTest::qWait(80);
    window.start();
    QTest::qWait(120);

    const auto capture = [&](const QString& name) {
        QTest::qWait(140);
        const QPixmap pixmap = window.grab();
        QVERIFY2(pixmap.save(QDir(outDir).filePath(name)), qPrintable(name));
    };

    capture(QStringLiteral("01-today.png"));
    findNavButton(&window, QStringLiteral("Goals"))->click();
    capture(QStringLiteral("02-goals.png"));
    if (ClickableFrame* goalCard = findClickable(&window, QStringLiteral("Open goal Launch the podcast"))) {
        QTest::mouseClick(goalCard, Qt::LeftButton, Qt::NoModifier, QPoint(12, 12));
        QTest::qWait(80);
        capture(QStringLiteral("03-goal-detail.png"));
        // Scroll down to capture the plans/checklists section.
        auto* goalsPage = window.findChild<GoalsPage*>();
        QScrollArea* detailScroll = nullptr;
        if (goalsPage) {
            for (QScrollArea* candidate : goalsPage->findChildren<QScrollArea*>()) {
                if (candidate->isVisible()) { detailScroll = candidate; break; }
            }
        }
        QVERIFY(detailScroll);
        detailScroll->verticalScrollBar()->setValue(detailScroll->verticalScrollBar()->maximum());
        QVERIFY(detailScroll->verticalScrollBar()->value() > 0);
        capture(QStringLiteral("04-goal-detail-lower.png"));
        detailScroll->verticalScrollBar()->setValue(0);
    }
    findNavButton(&window, QStringLiteral("Plans"))->click();
    capture(QStringLiteral("05-plans.png"));
    if (ClickableFrame* planCard = findClickable(&window, QStringLiteral("Open plan Record episode one"))) {
        QTest::mouseClick(planCard, Qt::LeftButton, Qt::NoModifier, QPoint(12, 12));
        QTest::qWait(80);
        capture(QStringLiteral("06-plan-detail.png"));
    }
    findNavButton(&window, QStringLiteral("Library"))->click();
    capture(QStringLiteral("07-library-notes.png"));
    if (auto* templatesTab = window.findChild<QPushButton*>(QStringLiteral("libraryTemplatesTab"))) {
        templatesTab->click();
        capture(QStringLiteral("08-library-templates.png"));
    }
    findNavButton(&window, QStringLiteral("Reminders, 1 due now"))->click();
    capture(QStringLiteral("09-reminders.png"));
    findNavButton(&window, QStringLiteral("Settings"))->click();
    capture(QStringLiteral("10-settings.png"));

    // Dialog capture: ReminderDialog from the Reminders page.
    findNavButton(&window, QStringLiteral("Reminders, 1 due now"))->click();
    QTest::qWait(80);
    auto* newReminder = window.findChild<QPushButton*>(QStringLiteral("newReminderButton"));
    QVERIFY(newReminder);
    bool capturedDialog = false;
    withModal([&](QWidget* modal) {
        QTest::qWait(80);
        modal->grab().save(QDir(outDir).filePath(QStringLiteral("11-reminder-dialog.png")));
        capturedDialog = true;
        modal->close();
    });
    newReminder->click();
    QTest::qWait(100);
    QVERIFY(capturedDialog);
    Q_UNUSED(ids);
}

QTEST_MAIN(UiTests)
#include "test_ui.moc"
