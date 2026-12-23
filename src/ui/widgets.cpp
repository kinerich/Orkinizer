#include "ui/widgets.h"

#include "ui/icons.h"
#include "ui/theme.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QStyle>
#include <QStyleOption>
#include <QTextDocument>
#include <QVBoxLayout>

#include <algorithm>

namespace ork::ui {

void setRole(QWidget* widget, const char* role)
{
    widget->setProperty("role", QString::fromLatin1(role));
    repolish(widget);
}

void setTone(QWidget* widget, const char* tone)
{
    widget->setProperty("tone", QString::fromLatin1(tone));
    repolish(widget);
}

void setVariant(QAbstractButton* button, const char* variant)
{
    button->setProperty("variant", QString::fromLatin1(variant));
    repolish(button);
}

void repolish(QWidget* widget)
{
    if (!widget) return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

QLabel* label(const QString& text, const char* role, QWidget* parent)
{
    auto* widget = new QLabel(text, parent);
    widget->setTextFormat(Qt::PlainText);
    setRole(widget, role);
    return widget;
}

QLabel* wrapLabel(const QString& text, const char* role, QWidget* parent)
{
    QLabel* widget = label(text, role, parent);
    widget->setWordWrap(true);
    return widget;
}

QLabel* badge(const QString& text, const char* tone, QWidget* parent)
{
    auto* widget = new QLabel(text, parent);
    widget->setTextFormat(Qt::PlainText);
    widget->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    widget->setAlignment(Qt::AlignCenter);
    setRole(widget, "badge");
    setTone(widget, tone);
    return widget;
}

QPushButton* button(const QString& text, const char* variant, const QString& iconName, QWidget* parent)
{
    auto* widget = new QPushButton(text, parent);
    widget->setCursor(Qt::PointingHandCursor);
    widget->setFocusPolicy(Qt::StrongFocus);
    setVariant(widget, variant);
    if (!iconName.isEmpty()) {
        QColor color = QColor(theme::kText);
        if (QString::fromLatin1(variant) == QStringLiteral("primary")
            || QString::fromLatin1(variant) == QStringLiteral("danger")) {
            color = QColor(QStringLiteral("#FFFFFF"));
        } else if (QString::fromLatin1(variant) == QStringLiteral("link")) {
            color = QColor(theme::kAccent);
        } else if (QString::fromLatin1(variant).startsWith(QStringLiteral("ghost"))
                   || QString::fromLatin1(variant) == QStringLiteral("back")) {
            color = QColor(theme::kTextMuted);
        }
        widget->setIcon(icons::icon(iconName, color, 16));
        widget->setIconSize(QSize(16, 16));
    }
    return widget;
}

QToolButton* iconButton(const QString& iconName, const QString& tooltip, const char* variant, QWidget* parent)
{
    auto* widget = new QToolButton(parent);
    widget->setCursor(Qt::PointingHandCursor);
    widget->setToolTip(tooltip);
    widget->setAccessibleName(tooltip);
    widget->setAutoRaise(true);
    widget->setIconSize(QSize(17, 17));
    const bool danger = QString::fromLatin1(variant) == QStringLiteral("iconDanger");
    widget->setIcon(icons::icon(iconName, danger ? QColor(theme::kDanger) : QColor(theme::kTextMuted), 18));
    widget->setProperty("variant", QString::fromLatin1(variant));
    widget->setFocusPolicy(Qt::StrongFocus);
    return widget;
}

QFrame* card(const QString& objectName, QWidget* parent)
{
    auto* frame = new QFrame(parent);
    frame->setFrameShape(QFrame::NoFrame);
    frame->setObjectName(objectName);
    return frame;
}

QFrame* divider(QWidget* parent)
{
    auto* line = new QFrame(parent);
    line->setFrameShape(QFrame::NoFrame);
    line->setObjectName(QStringLiteral("divider"));
    line->setFixedHeight(1);
    return line;
}

void clearLayout(QLayout* layout)
{
    if (!layout) return;
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        if (QLayout* child = item->layout()) {
            clearLayout(child);
        }
        delete item;
    }
}

QString markdownToHtml(const QString& markdown)
{
    QTextDocument document;
    document.setDefaultStyleSheet(QStringLiteral(
        "body { color: #34414A; font-family: 'Inter', 'Noto Sans', sans-serif; font-size: 13px; line-height: 1.5; }"
        "h1 { font-size: 21px; font-weight: 700; color: #1F2A30; margin-top: 4px; margin-bottom: 8px; }"
        "h2 { font-size: 17px; font-weight: 600; color: #1F2A30; margin-top: 12px; margin-bottom: 6px; }"
        "h3 { font-size: 14px; font-weight: 600; color: #1F2A30; margin-top: 10px; margin-bottom: 4px; }"
        "p { margin-top: 4px; margin-bottom: 8px; }"
        "a { color: #2F6B5A; }"
        "code { background-color: #F0EEE8; color: #34414A; }"
        "blockquote { color: #5F6B73; margin-left: 12px; }"
        "li { margin-bottom: 2px; }"));
    document.setMarkdown(markdown.isEmpty() ? QStringLiteral("_Nothing written yet._") : markdown);
    return document.toHtml();
}

FlowLayout::FlowLayout(QWidget* parent, int hSpacing, int vSpacing)
    : QLayout(parent)
    , m_hSpacing(hSpacing)
    , m_vSpacing(vSpacing)
{
    setContentsMargins(0, 0, 0, 0);
}

FlowLayout::~FlowLayout()
{
    while (QLayoutItem* item = takeAt(0)) {
        delete item;
    }
}

void FlowLayout::addItem(QLayoutItem* item)
{
    m_items.append(item);
}

int FlowLayout::horizontalSpacing() const
{
    return m_hSpacing;
}

int FlowLayout::verticalSpacing() const
{
    return m_vSpacing;
}

Qt::Orientations FlowLayout::expandingDirections() const
{
    return {};
}

bool FlowLayout::hasHeightForWidth() const
{
    return true;
}

int FlowLayout::heightForWidth(int width) const
{
    return doLayout(QRect(0, 0, width, 0), true);
}

int FlowLayout::count() const
{
    return static_cast<int>(m_items.size());
}

QLayoutItem* FlowLayout::itemAt(int index) const
{
    return m_items.value(index);
}

QSize FlowLayout::minimumSize() const
{
    QSize size;
    for (const QLayoutItem* item : m_items) {
        size = size.expandedTo(item->minimumSize());
    }
    const QMargins margins = contentsMargins();
    return size + QSize(margins.left() + margins.right(), margins.top() + margins.bottom());
}

void FlowLayout::setGeometry(const QRect& rect)
{
    QLayout::setGeometry(rect);
    doLayout(rect, false);
}

QSize FlowLayout::sizeHint() const
{
    return minimumSize();
}

QLayoutItem* FlowLayout::takeAt(int index)
{
    if (index < 0 || index >= static_cast<int>(m_items.size())) {
        return nullptr;
    }
    return m_items.takeAt(index);
}

int FlowLayout::doLayout(const QRect& rect, bool testOnly) const
{
    const QMargins margins = contentsMargins();
    const QRect effective = rect.adjusted(margins.left(), margins.top(), -margins.right(), -margins.bottom());
    int x = effective.x();
    int y = effective.y();
    int lineHeight = 0;

    for (QLayoutItem* item : m_items) {
        if (!item || !item->widget() || !item->widget()->isVisibleTo(parentWidget())) {
            continue;
        }
        QSize hint = item->sizeHint();
        int nextX = x + hint.width() + m_hSpacing;
        if (nextX - m_hSpacing > effective.right() + 1 && lineHeight > 0) {
            x = effective.x();
            y += lineHeight + m_vSpacing;
            nextX = x + hint.width() + m_hSpacing;
            lineHeight = 0;
        }
        if (!testOnly) {
            item->setGeometry(QRect(QPoint(x, y), hint));
        }
        x = nextX;
        lineHeight = std::max(lineHeight, hint.height());
    }
    return y + lineHeight - rect.y() + margins.bottom();
}

ClickableFrame::ClickableFrame(QWidget* parent)
    : QFrame(parent)
{
    setFrameShape(QFrame::NoFrame);
    setObjectName(QStringLiteral("clickableCard"));
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_Hover, true);
}

void ClickableFrame::setAccessibleName(const QString& name)
{
    QFrame::setAccessibleName(name);
}

QSize ClickableFrame::sizeHint() const
{
    return QFrame::sizeHint().expandedTo(QSize(240, 64));
}

void ClickableFrame::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint()) && m_onClick) {
        m_onClick();
    }
    QFrame::mouseReleaseEvent(event);
}

void ClickableFrame::keyPressEvent(QKeyEvent* event)
{
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space)
        && m_onClick) {
        m_onClick();
        event->accept();
        return;
    }
    QFrame::keyPressEvent(event);
}

QWidget* emptyState(const QString& iconName, const QString& title, const QString& body,
                    const QString& actionText, std::function<void()> action, QWidget* parent)
{
    auto* container = new QWidget(parent);
    container->setObjectName(QStringLiteral("transparent"));
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(24, 36, 24, 36);
    layout->setSpacing(10);
    layout->setAlignment(Qt::AlignHCenter);

    auto* iconLabel = new QLabel(container);
    iconLabel->setObjectName(QStringLiteral("emptyIcon"));
    iconLabel->setFixedSize(56, 56);
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->setPixmap(icons::pixmap(iconName, QColor(theme::kAccent), 24));
    layout->addWidget(iconLabel, 0, Qt::AlignHCenter);

    QLabel* titleLabel = label(title, "sectionTitle", container);
    titleLabel->setAlignment(Qt::AlignCenter);
    layout->addSpacing(2);
    layout->addWidget(titleLabel);

    QLabel* bodyLabel = wrapLabel(body, "muted", container);
    bodyLabel->setAlignment(Qt::AlignCenter);
    bodyLabel->setMaximumWidth(420);
    layout->addWidget(bodyLabel, 0, Qt::AlignHCenter);

    if (!actionText.isEmpty() && action) {
        layout->addSpacing(8);
        QPushButton* actionButton = button(actionText, "primary", QStringLiteral("plus"), container);
        QObject::connect(actionButton, &QPushButton::clicked, container, [action]() { action(); });
        layout->addWidget(actionButton, 0, Qt::AlignHCenter);
    }
    return container;
}

QWidget* sectionHeader(const QString& title, const QString& actionText, std::function<void()> action, QWidget* parent)
{
    auto* row = new QWidget(parent);
    row->setObjectName(QStringLiteral("transparent"));
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    layout->addWidget(label(title, "sectionTitle", row));
    layout->addStretch(1);
    if (!actionText.isEmpty() && action) {
        QPushButton* actionButton = button(actionText, "link", QStringLiteral("plus"), row);
        QObject::connect(actionButton, &QPushButton::clicked, row, [action]() { action(); });
        layout->addWidget(actionButton);
    }
    return row;
}

PageCanvas makePageCanvas(QWidget* page, int maxWidth, int topMargin)
{
    PageCanvas canvas;
    page->setObjectName(QStringLiteral("pageCanvas"));
    page->setAttribute(Qt::WA_StyledBackground, true);
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    canvas.scroll = new QScrollArea(page);
    canvas.scroll->setWidgetResizable(true);
    canvas.scroll->setFrameShape(QFrame::NoFrame);
    canvas.scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    root->addWidget(canvas.scroll);

    auto* outer = new QWidget(canvas.scroll);
    outer->setObjectName(QStringLiteral("transparent"));
    auto* outerLayout = new QHBoxLayout(outer);
    outerLayout->setContentsMargins(0, 0, 0, 0);
    outerLayout->setSpacing(0);
    outerLayout->addStretch(1);

    canvas.content = new QWidget(outer);
    canvas.content->setObjectName(QStringLiteral("pageScrollContents"));
    canvas.content->setMaximumWidth(maxWidth);
    canvas.content->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    canvas.layout = new QVBoxLayout(canvas.content);
    canvas.layout->setContentsMargins(32, topMargin, 32, 40);
    canvas.layout->setSpacing(16);
    outerLayout->addWidget(canvas.content, 100);
    outerLayout->addStretch(1);

    canvas.scroll->setWidget(outer);
    return canvas;
}

} // namespace ork::ui
