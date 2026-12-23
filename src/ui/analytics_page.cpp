#include "ui/analytics_page.h"
#include "ui/widgets.h"

#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>

using namespace ork;
using namespace ork::ui;

namespace {

QWidget* makeStat(const QString& value, const QString& caption, QWidget* parent)
{
    auto* frame = card(QStringLiteral("statCard"), parent);
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(2);
    auto* valueLabel = label(value, "statValue", frame);
    auto* captionLabel = wrapLabel(caption, "statLabel", frame);
    layout->addWidget(valueLabel);
    layout->addWidget(captionLabel);
    return frame;
}

}

AnalyticsPage::AnalyticsPage(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("analyticsPage"));
    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 20);
    root->setSpacing(14);

    QLabel* heading = label(QStringLiteral("Analytics"), "pageTitle", this);
    root->addWidget(heading);
    QLabel* subtitle = wrapLabel(
        QStringLiteral("A calm summary of your goals, plans, checklists, notes, and reminders."),
        "pageSubtitle", this);
    root->addWidget(subtitle);

    QList<QWidget*> stats;
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("Goals"), this));
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("Active goals"), this));
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("Achieved goals"), this));
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("Paused goals"), this));
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("Plans"), this));
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("Done plans"), this));
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("In progress plans"), this));
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("Checklist items"), this));
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("Done checklist items"), this));
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("Notes"), this));
    stats.append(makeStat(QStringLiteral("0"), QStringLiteral("Reminders"), this));

    QGridLayout* statsLayout = new QGridLayout(this);
    statsLayout->setContentsMargins(0, 0, 0, 0);
    statsLayout->setHorizontalSpacing(10);
    statsLayout->setVerticalSpacing(10);
    int row = 0;
    int col = 0;
    for (QWidget* stat : stats) {
        statsLayout->addWidget(stat, col, row);
        ++col;
        if (col >= 4) { ++row; col = 0; }
    }
    root->addLayout(statsLayout, 0);
}
