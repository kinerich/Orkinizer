#include "ui/main_window.h"

#include "ui/goals_page.h"
#include "ui/icons.h"
#include "ui/library_page.h"
#include "ui/plans_page.h"
#include "ui/reminders_page.h"
#include "ui/settings_page.h"
#include "ui/analytics_page.h"
#include "ui/assistant_page.h"
#include "ui/theme.h"
#include "ui/today_page.h"
#include "ui/widgets.h"

#include <QAction>
#include <QButtonGroup>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QResizeEvent>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace ork::ui {

namespace {
constexpr int kPageToday = 0;
constexpr int kPageGoals = 1;
constexpr int kPagePlans = 2;
constexpr int kPageLibrary = 3;
constexpr int kPageReminders = 4;
constexpr int kPageSettings = 5;
constexpr int kPageAnalytics = 6;
constexpr int kPageAssistant = 7;
constexpr int kPageCount = 8;
} // namespace

MainWindow::MainWindow(Database& database, Clock& clock, NotificationPort& notifier, QWidget* parent)
    : QMainWindow(parent)
    , m_database(database)
    , m_clock(clock)
    , m_notifier(notifier)
    , m_goalService(database, clock)
    , m_planService(database, clock)
    , m_checklistService(database, clock)
    , m_libraryService(database, clock)
    , m_reminderService(database, clock)
    , m_todayService(database, clock)
    , m_backupService(database, clock)
    , m_scheduler(m_reminderService, notifier)
{
    setWindowTitle(QStringLiteral("Orkinizer"));
    setWindowIcon(icons::appIcon());
    setMinimumSize(1080, 700);
    resize(1320, 840);

    buildUi();

    connect(&m_scheduler, &ReminderScheduler::remindersChanged, this, [this]() { handleSchedulerChange(); });
    connect(m_todayPage, &TodayPage::dataChanged, this, [this]() { refreshAll(); });
    connect(m_todayPage, &TodayPage::openPlanRequested, this, [this](const Id& planId) {
        navigateTo(kPagePlans);
        m_plansPage->showPlan(planId);
    });
    connect(m_todayPage, &TodayPage::openRemindersRequested, this, [this]() { navigateTo(kPageReminders); });
    connect(m_todayPage, &TodayPage::createGoalRequested, this, [this]() {
        navigateTo(kPageGoals);
        m_goalsPage->beginCreateGoal();
    });
    connect(m_todayPage, &TodayPage::newPlanRequested, this, [this]() {
        navigateTo(kPagePlans);
        m_plansPage->beginCreatePlan();
    });
    connect(m_goalsPage, &GoalsPage::openPlanRequested, this, [this](const Id& planId) {
        navigateTo(kPagePlans);
        m_plansPage->showPlan(planId);
    });
    connect(m_goalsPage, &GoalsPage::dataChanged, this, [this]() { refreshAll(); });
    connect(m_plansPage, &PlansPage::openGoalRequested, this, [this](const Id& goalId) {
        navigateTo(kPageGoals);
        m_goalsPage->showGoal(goalId);
    });
    connect(m_plansPage, &PlansPage::dataChanged, this, [this]() { refreshAll(); });
    connect(m_libraryPage, &LibraryPage::dataChanged, this, [this]() { refreshAll(); });
    connect(m_libraryPage, &LibraryPage::notifyRequested, this, [this](const QString& message, bool error) {
        showToast(message, error);
    });
    connect(m_remindersPage, &RemindersPage::dataChanged, this, [this]() { refreshAll(); });
    connect(m_remindersPage, &RemindersPage::notifyRequested, this, [this](const QString& message, bool error) {
        showToast(message, error);
    });
    connect(m_settingsPage, &SettingsPage::dataChanged, this, [this]() { refreshAll(); });
    connect(m_settingsPage, &SettingsPage::notifyRequested, this, [this](const QString& message, bool error) {
        showToast(message, error);
    });

    refreshAll();
}

void MainWindow::start()
{
    m_scheduler.start();
    refreshDueBanner();
}

void MainWindow::buildUi()
{
    auto* central = new QWidget(this);
    central->setObjectName(QStringLiteral("central"));
    setCentralWidget(central);
    central->installEventFilter(this);

    auto* root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(buildSidebar());
    root->addWidget(buildContent(), 1);

    m_toast = new QFrame(central);
    m_toast->setObjectName(QStringLiteral("toastFrame"));
    m_toast->setProperty("kind", QStringLiteral("info"));
    m_toast->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    auto* toastLayout = new QHBoxLayout(m_toast);
    toastLayout->setContentsMargins(16, 10, 16, 10);
    m_toastLabel = new QLabel(m_toast);
    m_toastLabel->setObjectName(QStringLiteral("toastLabel"));
    m_toastLabel->setTextFormat(Qt::PlainText);
    m_toastLabel->setMaximumWidth(540);
    m_toastLabel->setWordWrap(true);
    toastLayout->addWidget(m_toastLabel);
    m_toast->hide();
    m_toast->raise();

    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    m_toastTimer->setInterval(3600);
    connect(m_toastTimer, &QTimer::timeout, m_toast, &QWidget::hide);

    const auto addShortcut = [this](const QKeySequence& sequence, std::function<void()> action) {
        auto* shortcut = new QShortcut(sequence, this);
        connect(shortcut, &QShortcut::activated, this, [action]() { action(); });
    };
    addShortcut(QKeySequence(QStringLiteral("Ctrl+1")), [this]() { navigateTo(kPageToday); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+2")), [this]() { navigateTo(kPageGoals); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+3")), [this]() { navigateTo(kPagePlans); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+4")), [this]() { navigateTo(kPageLibrary); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+5")), [this]() { navigateTo(kPageReminders); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+,")), [this]() { navigateTo(kPageSettings); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+6")), [this]() { navigateTo(kPageAnalytics); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+7")), [this]() { navigateTo(kPageAssistant); });
    addShortcut(QKeySequence::New, [this]() { showQuickAddMenu(); });
}

QWidget* MainWindow::buildSidebar()
{
    auto* sidebar = new QFrame(this);
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(226);
    auto* layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(16, 20, 16, 16);
    layout->setSpacing(4);

    auto* brandRow = new QHBoxLayout();
    brandRow->setSpacing(10);
    auto* brandMark = new QLabel(sidebar);
    brandMark->setObjectName(QStringLiteral("brandMark"));
    brandMark->setFixedSize(36, 36);
    brandMark->setAlignment(Qt::AlignCenter);
    brandMark->setPixmap(icons::pixmap(QStringLiteral("leaf"), QColor(QStringLiteral("#FFFFFF")), 20));
    brandRow->addWidget(brandMark, 0, Qt::AlignVCenter);
    auto* brandText = new QVBoxLayout();
    brandText->setSpacing(0);
    auto* brandName = new QLabel(QStringLiteral("Orkinizer"), sidebar);
    brandName->setObjectName(QStringLiteral("brandName"));
    auto* brandTag = new QLabel(QStringLiteral("Follow through, calmly"), sidebar);
    brandTag->setObjectName(QStringLiteral("brandTag"));
    brandText->addWidget(brandName);
    brandText->addWidget(brandTag);
    brandRow->addLayout(brandText, 1);
    layout->addLayout(brandRow);
    layout->addSpacing(18);

    m_quickAddButton = new QPushButton(QStringLiteral("Quick add"), sidebar);
    m_quickAddButton->setObjectName(QStringLiteral("quickAddButton"));
    m_quickAddButton->setCursor(Qt::PointingHandCursor);
    m_quickAddButton->setIcon(icons::icon(QStringLiteral("plus"), QColor(QStringLiteral("#FFFFFF")), 16));
    m_quickAddButton->setIconSize(QSize(16, 16));
    m_quickAddButton->setToolTip(QStringLiteral("Quick add (Ctrl+N)"));
    m_quickAddButton->setAccessibleName(QStringLiteral("Quick add"));
    connect(m_quickAddButton, &QPushButton::clicked, this, [this]() { showQuickAddMenu(); });
    layout->addWidget(m_quickAddButton);
    layout->addSpacing(16);

    auto* section = new QLabel(QStringLiteral("WORKSPACE"), sidebar);
    section->setObjectName(QStringLiteral("navSection"));
    layout->addWidget(section);
    layout->addSpacing(2);

    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);

    struct NavItem {
        int index;
        QString title;
        QString icon;
        QString shortcut;
    };
    const QList<NavItem> items = {
        {kPageToday, QStringLiteral("Today"), QStringLiteral("sun"), QStringLiteral("Ctrl+1")},
        {kPageGoals, QStringLiteral("Goals"), QStringLiteral("target"), QStringLiteral("Ctrl+2")},
        {kPagePlans, QStringLiteral("Plans"), QStringLiteral("calendar"), QStringLiteral("Ctrl+3")},
        {kPageLibrary, QStringLiteral("Library"), QStringLiteral("book"), QStringLiteral("Ctrl+4")},
        {kPageReminders, QStringLiteral("Reminders"), QStringLiteral("bell"), QStringLiteral("Ctrl+5")},
    };
    for (const NavItem& item : items) {
        auto* navButton = new QPushButton(item.title, sidebar);
        navButton->setObjectName(QStringLiteral("navButton"));
        navButton->setCheckable(true);
        navButton->setCursor(Qt::PointingHandCursor);
        navButton->setIcon(icons::statefulIcon(item.icon, QColor(theme::kTextMuted), QColor(theme::kAccent), 18));
        navButton->setIconSize(QSize(18, 18));
        navButton->setToolTip(QStringLiteral("%1 (%2)").arg(item.title, item.shortcut));
        navButton->setAccessibleName(item.title);
        m_navGroup->addButton(navButton, item.index);
        layout->addWidget(navButton);
        if (item.index == kPageReminders) m_remindersNavButton = navButton;
    }
    if (auto* todayButton = m_navGroup->button(kPageToday)) todayButton->setChecked(true);

    layout->addStretch(1);
    auto* dividerLine = new QFrame(sidebar);
    dividerLine->setObjectName(QStringLiteral("sidebarDivider"));
    dividerLine->setFixedHeight(1);
    layout->addWidget(dividerLine);
    layout->addSpacing(6);

    auto* settingsButton = new QPushButton(QStringLiteral("Settings"), sidebar);
    settingsButton->setObjectName(QStringLiteral("navButton"));
    settingsButton->setCheckable(true);
    settingsButton->setCursor(Qt::PointingHandCursor);
    settingsButton->setIcon(icons::statefulIcon(QStringLiteral("settings"), QColor(theme::kTextMuted), QColor(theme::kAccent), 18));
    settingsButton->setIconSize(QSize(18, 18));
    settingsButton->setToolTip(QStringLiteral("Settings (Ctrl+,)"));
    settingsButton->setAccessibleName(QStringLiteral("Settings"));
    m_navGroup->addButton(settingsButton, kPageSettings);
    layout->addWidget(settingsButton);

    auto* analyticsButton = new QPushButton(QStringLiteral("Analytics"), sidebar);
    analyticsButton->setObjectName(QStringLiteral("navButton"));
    analyticsButton->setCheckable(true);
    analyticsButton->setCursor(Qt::PointingHandCursor);
    analyticsButton->setIcon(icons::statefulIcon(QStringLiteral("chart"), QColor(theme::kTextMuted), QColor(theme::kAccent), 18));
    analyticsButton->setIconSize(QSize(18, 18));
    analyticsButton->setToolTip(QStringLiteral("Analytics (Ctrl+6)"));
    analyticsButton->setAccessibleName(QStringLiteral("Analytics"));
    m_navGroup->addButton(analyticsButton, kPageAnalytics);
    layout->addWidget(analyticsButton);

    auto* assistantButton = new QPushButton(QStringLiteral("Assistant"), sidebar);
    assistantButton->setObjectName(QStringLiteral("navButton"));
    assistantButton->setCheckable(true);
    assistantButton->setCursor(Qt::PointingHandCursor);
    assistantButton->setIcon(icons::statefulIcon(QStringLiteral("leaf"), QColor(theme::kTextMuted), QColor(theme::kAccent), 18));
    assistantButton->setIconSize(QSize(18, 18));
    assistantButton->setToolTip(QStringLiteral("Assistant (Ctrl+7)"));
    assistantButton->setAccessibleName(QStringLiteral("Assistant"));
    m_navGroup->addButton(assistantButton, kPageAssistant);
    layout->addWidget(assistantButton);

    auto* footer = new QLabel(QStringLiteral("Local-first  ·  v1.0.0"), sidebar);
    footer->setProperty("role", QStringLiteral("meta"));
    footer->setContentsMargins(12, 8, 0, 0);
    layout->addWidget(footer);

    connect(m_navGroup, &QButtonGroup::idClicked, this, [this](int id) { navigateTo(id); });
    return sidebar;
}

QWidget* MainWindow::buildContent()
{
    auto* container = new QWidget(this);
    container->setObjectName(QStringLiteral("transparent"));
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_dueBanner = new QFrame(container);
    m_dueBanner->setObjectName(QStringLiteral("dueBanner"));
    auto* bannerLayout = new QHBoxLayout(m_dueBanner);
    bannerLayout->setContentsMargins(14, 8, 10, 8);
    bannerLayout->setSpacing(8);
    auto* icon = new QLabel(m_dueBanner);
    icon->setPixmap(icons::pixmap(QStringLiteral("bell"), QColor(theme::kWarning), 16));
    bannerLayout->addWidget(icon);
    m_dueBannerLabel = label(QString(), "body", m_dueBanner);
    m_dueBannerLabel->setStyleSheet(QStringLiteral("color: #7A3305; font-weight: 600;"));
    bannerLayout->addWidget(m_dueBannerLabel, 1);
    QPushButton* review = button(QStringLiteral("Review reminders"), "link", {}, m_dueBanner);
    review->setObjectName(QStringLiteral("dueBannerReviewButton"));
    connect(review, &QPushButton::clicked, this, [this]() { navigateTo(kPageReminders); });
    bannerLayout->addWidget(review);
    auto* bannerWrap = new QWidget(container);
    bannerWrap->setObjectName(QStringLiteral("transparent"));
    auto* bannerWrapLayout = new QHBoxLayout(bannerWrap);
    bannerWrapLayout->setContentsMargins(26, 14, 26, 0);
    bannerWrapLayout->addWidget(m_dueBanner);
    m_dueBanner->hide();
    layout->addWidget(bannerWrap);

    m_stack = new QStackedWidget(container);
    m_stack->setObjectName(QStringLiteral("pageStack"));
    m_todayPage = new TodayPage(m_todayService, m_reminderService, m_checklistService, m_clock, m_stack);
    m_goalsPage = new GoalsPage(m_goalService, m_planService, m_checklistService, m_libraryService, m_clock, m_stack);
    m_plansPage = new PlansPage(m_planService, m_goalService, m_checklistService, m_clock, m_stack);
    m_libraryPage = new LibraryPage(m_libraryService, m_checklistService, m_goalService, m_planService, m_clock, m_stack);
    m_remindersPage = new RemindersPage(m_reminderService, m_goalService, m_planService, m_checklistService, m_clock, m_stack);
    m_settingsPage = new SettingsPage(m_database, m_backupService, m_notifier, m_clock, m_stack);
    m_analyticsPage = new AnalyticsPage(m_stack);
    m_assistantPage = new AssistantPage(m_stack);
    m_stack->addWidget(m_todayPage);
    m_stack->addWidget(m_goalsPage);
    m_stack->addWidget(m_plansPage);
    m_stack->addWidget(m_libraryPage);
    m_stack->addWidget(m_remindersPage);
    m_stack->addWidget(m_settingsPage);
    m_stack->addWidget(m_analyticsPage);
    m_stack->addWidget(m_assistantPage);
    m_stack->setCurrentIndex(kPageToday);
    layout->addWidget(m_stack, 1);
    return container;
}

void MainWindow::navigateTo(int index)
{
    if (index < 0 || index >= kPageCount || !m_stack) return;
    m_stack->setCurrentIndex(index);
    if (m_navGroup) {
        if (auto* button = m_navGroup->button(index)) button->setChecked(true);
    }
    if (index == kPageToday) m_todayPage->refresh();
    else if (index == kPageReminders) m_remindersPage->refresh();
}

void MainWindow::refreshAll()
{
    if (!m_todayPage) return;
    m_todayPage->refresh();
    m_goalsPage->refresh();
    m_plansPage->refresh();
    m_libraryPage->refresh();
    m_remindersPage->refresh();
    m_settingsPage->refresh();
    refreshDueBanner();
}

void MainWindow::refreshDueBanner()
{
    if (!m_dueBanner) return;
    const Result<QList<Reminder>> reminders = m_reminderService.list();
    int dueCount = 0;
    QString firstTitle;
    if (reminders.ok()) {
        for (const Reminder& reminder : reminders.value) {
            if (reminder.status == ReminderStatus::Fired) {
                if (dueCount == 0) firstTitle = reminder.title;
                ++dueCount;
            }
        }
    }
    updateReminderNavCount(dueCount);
    if (dueCount == 0) {
        m_dueBanner->hide();
        return;
    }
    const QString text = dueCount == 1
        ? QStringLiteral("1 reminder needs your attention — %1").arg(firstTitle)
        : QStringLiteral("%1 reminders need your attention — %2, and more").arg(dueCount).arg(firstTitle);
    m_dueBannerLabel->setText(text);
    m_dueBanner->show();
}

void MainWindow::updateReminderNavCount(int count)
{
    if (!m_remindersNavButton) return;
    m_remindersNavButton->setText(count > 0 ? QStringLiteral("Reminders  (%1)").arg(count) : QStringLiteral("Reminders"));
    m_remindersNavButton->setAccessibleName(count > 0
        ? QStringLiteral("Reminders, %1 due now").arg(count)
        : QStringLiteral("Reminders"));
}

void MainWindow::handleSchedulerChange()
{
    if (m_todayPage) m_todayPage->refresh();
    if (m_remindersPage) m_remindersPage->refresh();
    refreshDueBanner();
}

void MainWindow::showQuickAddMenu()
{
    QMenu menu(this);
    const QColor iconColor(theme::kTextMuted);
    QAction* newGoal = menu.addAction(icons::icon(QStringLiteral("target"), iconColor, 16), QStringLiteral("New goal"));
    QAction* newPlan = menu.addAction(icons::icon(QStringLiteral("calendar"), iconColor, 16), QStringLiteral("New plan"));
    QAction* newNote = menu.addAction(icons::icon(QStringLiteral("notes"), iconColor, 16), QStringLiteral("New note"));
    QAction* newTemplate = menu.addAction(icons::icon(QStringLiteral("checklist"), iconColor, 16), QStringLiteral("New checklist template"));
    QAction* newReminder = menu.addAction(icons::icon(QStringLiteral("bell"), iconColor, 16), QStringLiteral("New reminder"));
    menu.addSeparator();
    QAction* goToday = menu.addAction(QStringLiteral("Go to Today"));
    QAction* chosen = nullptr;
    if (m_quickAddButton) {
        const QPoint globalPos = m_quickAddButton->mapToGlobal(QPoint(0, m_quickAddButton->height() + 6));
        chosen = menu.exec(globalPos);
    } else {
        chosen = menu.exec(QCursor::pos());
    }
    if (!chosen) return;
    if (chosen == newGoal) {
        navigateTo(kPageGoals);
        m_goalsPage->beginCreateGoal();
    } else if (chosen == newPlan) {
        navigateTo(kPagePlans);
        m_plansPage->beginCreatePlan();
    } else if (chosen == newNote) {
        navigateTo(kPageLibrary);
        m_libraryPage->beginCreateNote();
    } else if (chosen == newTemplate) {
        navigateTo(kPageLibrary);
        m_libraryPage->beginCreateTemplate();
    } else if (chosen == newReminder) {
        navigateTo(kPageReminders);
        m_remindersPage->beginCreateReminder();
    } else if (chosen == goToday) {
        navigateTo(kPageToday);
    }
}

void MainWindow::showToast(const QString& message, bool error)
{
    if (!m_toast || message.isEmpty()) return;
    m_toastLabel->setText(message);
    m_toast->setProperty("kind", error ? QStringLiteral("error") : QStringLiteral("info"));
    repolish(m_toast);
    m_toast->adjustSize();
    m_toast->show();
    m_toast->raise();
    positionToast();
    m_toastTimer->start();
}

void MainWindow::positionToast()
{
    if (!m_toast || !centralWidget()) return;
    const QSize size = m_toast->sizeHint().expandedTo(m_toast->size());
    m_toast->resize(size);
    const int x = (centralWidget()->width() - size.width()) / 2;
    const int y = centralWidget()->height() - size.height() - 26;
    m_toast->move(qMax(12, x), qMax(12, y));
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == centralWidget() && (event->type() == QEvent::Resize || event->type() == QEvent::Move)) {
        positionToast();
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    positionToast();
}

} // namespace ork::ui
