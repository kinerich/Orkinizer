#include "ui/analytics_page.h"
#include "ui/widgets.h"

#include <QHBoxLayout>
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
    auto* captionLabel = label(caption, "statLabel", frame);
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

    QHBoxLayout* statsLayout = new QHBoxLayout(this);
    statsLayout->setContentsMargins(0, 0, 0, 0);
    statsLayout->setSpacing(10);
    root->addLayout(statsLayout, 0);

    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("Goals"), this), 1);
    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("Active goals"), this), 1);
    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("Achieved goals"), this), 1);
    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("Paused goals"), this), 1);
    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("Plans"), this), 1);
    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("Done plans"), this), 1);
    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("In progress plans"), this), 1);
    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("Checklist items"), this), 1);
    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("Done checklist items"), this), 1);
    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("Notes"), this), 1);
    statsLayout->addWidget(makeStat(QStringLiteral("0"), QStringLiteral("Reminders"), this), 1);
}
