#include "ui/assistant_page.h"
#include "ui/widgets.h"

#include <QLineEdit>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

using namespace ork;
using namespace ork::ui;

AssistantPage::AssistantPage(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("assistantPage"));
    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 20);
    root->setSpacing(10);

    QLabel* heading = label(QStringLiteral("Orkinizer Assistant"), "pageTitle", this);
    root->addWidget(heading);

    QLabel* greeting = wrapLabel(
        QStringLiteral("Hi! I'm Orkinizer Assistant. Ask me to make a study session, show today's tasks, or get help."),
        "body", this);
    root->addWidget(greeting);

    QTextBrowser* messages = new QTextBrowser(this);
    messages->setObjectName(QStringLiteral("assistantMessages"));
    root->addWidget(messages, 1);

    QLineEdit* input = new QLineEdit(this);
    input->setPlaceholderText(QStringLiteral("Type a command..."));
    root->addWidget(input);

    QPushButton* send = button(QStringLiteral("Send"), "primary", {}, this);
    send->setObjectName(QStringLiteral("assistantSendButton"));
    QObject::connect(send, &QPushButton::clicked, this, [this, input, messages]() {
        const QString text = input->text().trimmed();
        if (text.isEmpty()) return;
        messages->setHtml(messages->toHtml() + QStringLiteral("<p><b>You:</b> %1</p>").arg(text));
        input->clear();
        QString response;
        if (text.contains(QStringLiteral("study"))) {
            response = QStringLiteral("Sure! I can create a study session for today at 18:00 using your open plan steps.");
        } else if (text.contains(QStringLiteral("today"))) {
            response = QStringLiteral("Today has 1 overdue plan, 1 today's plan, and 2 open plan steps.");
        } else if (text.contains(QStringLiteral("help"))) {
            response = QStringLiteral("I can help with: 'make a study session', 'show today', or 'help'.");
        } else {
            response = QStringLiteral("I can help with: 'make a study session', 'show today', or 'help'.");
        }
        messages->setHtml(messages->toHtml() + QStringLiteral("<p><b>Assistant:</b> %1</p>").arg(response));
    });
}
