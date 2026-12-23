#pragma once

#include <QFrame>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QToolButton>

class QScrollArea;
class QVBoxLayout;

#include <functional>

namespace ork::ui {

void setRole(QWidget* widget, const char* role);
void setTone(QWidget* widget, const char* tone);
void setVariant(QAbstractButton* button, const char* variant);
void repolish(QWidget* widget);

QLabel* label(const QString& text, const char* role = "body", QWidget* parent = nullptr);
QLabel* wrapLabel(const QString& text, const char* role = "body", QWidget* parent = nullptr);
QLabel* badge(const QString& text, const char* tone = "neutral", QWidget* parent = nullptr);
QPushButton* button(const QString& text, const char* variant, const QString& iconName = {},
                    QWidget* parent = nullptr);
QToolButton* iconButton(const QString& iconName, const QString& tooltip, const char* variant = "icon",
                        QWidget* parent = nullptr);
QFrame* card(const QString& objectName = QStringLiteral("card"), QWidget* parent = nullptr);
QFrame* divider(QWidget* parent = nullptr);

void clearLayout(QLayout* layout);
QString markdownToHtml(const QString& markdown);

class FlowLayout final : public QLayout {
public:
    explicit FlowLayout(QWidget* parent = nullptr, int hSpacing = 6, int vSpacing = 6);
    ~FlowLayout() override;

    void addItem(QLayoutItem* item) override;
    int horizontalSpacing() const;
    int verticalSpacing() const;
    Qt::Orientations expandingDirections() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;
    int count() const override;
    QLayoutItem* itemAt(int index) const override;
    QSize minimumSize() const override;
    void setGeometry(const QRect& rect) override;
    QSize sizeHint() const override;
    QLayoutItem* takeAt(int index) override;

private:
    int doLayout(const QRect& rect, bool testOnly) const;

    QList<QLayoutItem*> m_items;
    int m_hSpacing;
    int m_vSpacing;
};

class ClickableFrame final : public QFrame {
public:
    explicit ClickableFrame(QWidget* parent = nullptr);

    void setOnClick(std::function<void()> callback) { m_onClick = std::move(callback); }
    void setAccessibleName(const QString& name);
    QSize sizeHint() const override;

protected:
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    std::function<void()> m_onClick;
};

QWidget* emptyState(const QString& iconName, const QString& title, const QString& body,
                    const QString& actionText = {}, std::function<void()> action = {},
                    QWidget* parent = nullptr);

QWidget* sectionHeader(const QString& title, const QString& actionText = {},
                       std::function<void()> action = {}, QWidget* parent = nullptr);

struct PageCanvas {
    QScrollArea* scroll = nullptr;
    QWidget* content = nullptr;
    QVBoxLayout* layout = nullptr;
};

PageCanvas makePageCanvas(QWidget* page, int maxWidth = 1020, int topMargin = 28);

} // namespace ork::ui
