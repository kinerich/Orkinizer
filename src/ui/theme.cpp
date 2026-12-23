#include "ui/theme.h"

#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QPalette>
#include <QStyleFactory>
#include <QStyleHints>

namespace ork::ui::theme {

void applyTheme(QApplication& app)
{
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        app.setStyle(fusion);
    }

    QString family = QStringLiteral("Inter");
    const int fontId = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/InterVariable.ttf"));
    if (fontId >= 0) {
        const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
        if (!families.isEmpty()) {
            family = families.first();
        }
    }

    QFont appFont(family);
    appFont.setPointSizeF(10.0);
    appFont.setStyleStrategy(QFont::PreferAntialias);
    app.setFont(appFont);

    QPalette palette = app.palette();
    palette.setColor(QPalette::Window, QColor(kCanvas));
    palette.setColor(QPalette::WindowText, QColor(kText));
    palette.setColor(QPalette::Base, QColor(kSurface));
    palette.setColor(QPalette::AlternateBase, QColor(kSurfaceAlt));
    palette.setColor(QPalette::Text, QColor(kText));
    palette.setColor(QPalette::Button, QColor(kSurface));
    palette.setColor(QPalette::ButtonText, QColor(kText));
    palette.setColor(QPalette::Highlight, QColor(kAccent));
    palette.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#FFFFFF")));
    palette.setColor(QPalette::PlaceholderText, QColor(kTextFaint));
    palette.setColor(QPalette::ToolTipBase, QColor(kText));
    palette.setColor(QPalette::ToolTipText, QColor(QStringLiteral("#FFFFFF")));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(kTextFaint));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(kTextFaint));
    app.setPalette(palette);

    app.setStyleSheet(buildStylesheet());
}

QString buildStylesheet()
{
    return QStringLiteral(R"QSS(
* {
    outline: none;
}
QWidget {
    color: #1F2A30;
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 13px;
}
QMainWindow, QDialog {
    background: #F6F4EF;
}
QToolTip {
    background: #1F2A30;
    color: #FFFFFF;
    border: none;
    padding: 5px 8px;
    border-radius: 4px;
}
QFrame#sidebar {
    background: #FBFAF7;
    border-right: 1px solid #E5E1D8;
}
QLabel#brandName {
    font-size: 18px;
    font-weight: 700;
    color: #1F2A30;
}
QLabel#brandTag {
    font-size: 11px;
    color: #64707A;
}
QLabel#navSection {
    font-size: 10px;
    font-weight: 700;
    color: #8E9AA2;
    letter-spacing: 1px;
    padding: 4px 12px;
}
QPushButton#navButton {
    text-align: left;
    padding: 8px 12px;
    border: none;
    border-radius: 7px;
    background: transparent;
    color: #4B5563;
    font-size: 13px;
    font-weight: 500;
    min-height: 20px;
}
QPushButton#navButton:hover {
    background: #F0EEE8;
    color: #1F2A30;
}
QPushButton#navButton:checked {
    background: #E7F0EC;
    color: #255548;
    font-weight: 600;
}
QPushButton#quickAddButton {
    text-align: left;
    padding: 9px 12px;
    background: #2F6B5A;
    color: #FFFFFF;
    border: none;
    border-radius: 7px;
    font-weight: 600;
    font-size: 13px;
}
QPushButton#quickAddButton:hover {
    background: #255548;
}
QPushButton#quickAddButton:pressed {
    background: #1E463B;
}
QScrollArea, QScrollArea > QWidget, QScrollArea > QWidget > QWidget {
    background: transparent;
    border: none;
}
QWidget#pageCanvas, QWidget#pageScrollContents, QWidget#transparent {
    background: transparent;
}
QFrame#pageHeader {
    background: transparent;
    border: none;
}
QLabel[role="pageTitle"] {
    font-size: 26px;
    font-weight: 700;
    color: #1F2A30;
}
QLabel[role="pageSubtitle"] {
    font-size: 13px;
    color: #64707A;
}
QLabel[role="sectionTitle"] {
    font-size: 16px;
    font-weight: 600;
    color: #1F2A30;
}
QLabel[role="cardTitle"] {
    font-size: 14px;
    font-weight: 600;
    color: #1F2A30;
}
QLabel[role="body"] {
    font-size: 13px;
    color: #1F2A30;
}
QLabel[role="muted"] {
    font-size: 13px;
    color: #64707A;
}
QLabel[role="meta"] {
    font-size: 11px;
    color: #64707A;
}
QLabel[role="metaStrong"] {
    font-size: 11px;
    font-weight: 600;
    color: #4B5563;
}
QLabel[role="fieldLabel"] {
    font-size: 12px;
    font-weight: 600;
    color: #34414A;
}
QLabel[role="error"] {
    font-size: 12px;
    color: #B42318;
}
QLabel[role="itemText"] {
    font-size: 13px;
    color: #1F2A30;
}
QLabel[role="itemTextDone"] {
    font-size: 13px;
    color: #8E9AA2;
}
QLabel[role="statValue"] {
    font-size: 20px;
    font-weight: 700;
    color: #1F2A30;
}
QLabel[role="statLabel"] {
    font-size: 11px;
    color: #64707A;
}
QLabel[role="badge"] {
    border-radius: 9px;
    padding: 2px 8px;
    font-size: 11px;
    font-weight: 600;
}
QLabel[role="badge"][tone="neutral"] {
    background: #F0EEE8;
    color: #4B5563;
}
QLabel[role="badge"][tone="accent"] {
    background: #E7F0EC;
    color: #255548;
}
QLabel[role="badge"][tone="warning"] {
    background: #FEF3E2;
    color: #9A3F07;
}
QLabel[role="badge"][tone="danger"] {
    background: #FDECEA;
    color: #9B1C13;
}
QLabel[role="badge"][tone="muted"] {
    background: transparent;
    color: #64707A;
    padding: 0;
}
QLabel[role="tag"] {
    background: #F4F2ED;
    color: #55616A;
    border-radius: 10px;
    padding: 2px 8px;
    font-size: 11px;
    font-weight: 500;
}
QLabel[role="markdown"] {
    font-size: 13px;
    color: #34414A;
}
QPushButton {
    font-size: 13px;
}
QPushButton[variant="primary"] {
    background: #2F6B5A;
    color: #FFFFFF;
    border: 1px solid #2F6B5A;
    border-radius: 7px;
    padding: 7px 14px;
    font-weight: 600;
    min-height: 20px;
}
QPushButton[variant="primary"]:hover {
    background: #255548;
    border-color: #255548;
}
QPushButton[variant="primary"]:pressed {
    background: #1E463B;
}
QPushButton[variant="primary"]:disabled {
    background: #B9CCC5;
    border-color: #B9CCC5;
    color: #F4F7F5;
}
QPushButton[variant="secondary"] {
    background: #FFFFFF;
    color: #1F2A30;
    border: 1px solid #D5D0C4;
    border-radius: 7px;
    padding: 7px 13px;
    font-weight: 500;
    min-height: 20px;
}
QPushButton[variant="secondary"]:hover {
    background: #F7F5F0;
    border-color: #C4BEB1;
}
QPushButton[variant="secondary"]:pressed {
    background: #EFECE5;
}
QPushButton[variant="secondary"]:disabled {
    color: #8E9AA2;
    background: #F7F5F0;
}
QPushButton[variant="ghost"] {
    background: transparent;
    color: #4B5563;
    border: 1px solid transparent;
    border-radius: 6px;
    padding: 6px 9px;
    font-weight: 500;
}
QPushButton[variant="ghost"]:hover {
    background: #F0EEE8;
    color: #1F2A30;
}
QPushButton[variant="ghost"]:pressed {
    background: #E7E4DC;
}
QPushButton[variant="danger"] {
    background: #B42318;
    color: #FFFFFF;
    border: 1px solid #B42318;
    border-radius: 7px;
    padding: 7px 14px;
    font-weight: 600;
    min-height: 20px;
}
QPushButton[variant="danger"]:hover {
    background: #971A11;
}
QPushButton[variant="danger"]:pressed {
    background: #7E160E;
}
QPushButton[variant="ghostDanger"] {
    background: transparent;
    color: #B42318;
    border: 1px solid transparent;
    border-radius: 6px;
    padding: 6px 9px;
    font-weight: 500;
}
QPushButton[variant="ghostDanger"]:hover {
    background: #FDECEA;
}
QPushButton[variant="link"] {
    background: transparent;
    color: #2F6B5A;
    border: none;
    padding: 2px 0;
    font-weight: 600;
    text-align: left;
}
QPushButton[variant="link"]:hover {
    color: #255548;
}
QPushButton[variant="back"] {
    background: transparent;
    color: #64707A;
    border: none;
    padding: 4px 0;
    font-weight: 500;
    text-align: left;
}
QPushButton[variant="back"]:hover {
    color: #1F2A30;
}
QPushButton[role="chip"] {
    background: #F4F2ED;
    color: #55616A;
    border: 1px solid transparent;
    border-radius: 11px;
    padding: 3px 10px;
    font-size: 11px;
    font-weight: 500;
    min-height: 16px;
}
QPushButton[role="chip"]:hover {
    background: #ECE9E1;
}
QPushButton[role="chip"]:checked {
    background: #E7F0EC;
    color: #255548;
    border-color: #BCD5CC;
    font-weight: 600;
}
QPushButton[role="segment"] {
    background: transparent;
    color: #64707A;
    border: none;
    border-radius: 6px;
    padding: 5px 12px;
    font-weight: 500;
}
QPushButton[role="segment"]:hover {
    color: #1F2A30;
}
QPushButton[role="segment"]:checked {
    background: #FFFFFF;
    color: #1F2A30;
    font-weight: 600;
}
QFrame#segmentBar {
    background: #EFECE5;
    border-radius: 8px;
    border: none;
}
QToolButton[variant="icon"] {
    background: transparent;
    border: none;
    border-radius: 6px;
    padding: 4px;
}
QToolButton[variant="icon"]:hover {
    background: #F0EEE8;
}
QToolButton[variant="icon"]:pressed {
    background: #E7E4DC;
}
QToolButton[variant="iconDanger"] {
    background: transparent;
    border: none;
    border-radius: 6px;
    padding: 4px;
}
QToolButton[variant="iconDanger"]:hover {
    background: #FDECEA;
}
QToolButton::menu-indicator {
    image: none;
    width: 0px;
}
QLineEdit, QPlainTextEdit, QTextEdit, QComboBox, QDateEdit, QTimeEdit, QDateTimeEdit {
    background: #FFFFFF;
    color: #1F2A30;
    border: 1px solid #D5D0C4;
    border-radius: 7px;
    padding: 7px 10px;
    selection-background-color: #CFE3DB;
    selection-color: #1F2A30;
    font-size: 13px;
}
QLineEdit {
    min-height: 20px;
}
QLineEdit:hover, QPlainTextEdit:hover, QTextEdit:hover, QComboBox:hover, QDateEdit:hover, QTimeEdit:hover {
    border-color: #BDB7AA;
}
QLineEdit:focus, QPlainTextEdit:focus, QTextEdit:focus, QComboBox:focus, QDateEdit:focus, QTimeEdit:focus {
    border: 1px solid #2F6B5A;
}
QLineEdit:disabled, QPlainTextEdit:disabled, QTextEdit:disabled, QComboBox:disabled, QDateEdit:disabled, QTimeEdit:disabled {
    background: #F4F2ED;
    color: #8E9AA2;
}
QComboBox {
    padding-right: 26px;
}
QComboBox::drop-down, QDateEdit::drop-down, QTimeEdit::drop-down {
    border: none;
    background: transparent;
    width: 26px;
}
QComboBox QAbstractItemView {
    background: #FFFFFF;
    border: 1px solid #E5E1D8;
    border-radius: 6px;
    padding: 4px;
    selection-background-color: #E7F0EC;
    selection-color: #1F2A30;
    outline: none;
}
QComboBox QAbstractItemView::item {
    padding: 6px 8px;
    border-radius: 4px;
    min-height: 22px;
}
QDateEdit::up-button, QDateEdit::down-button, QTimeEdit::up-button, QTimeEdit::down-button {
    width: 16px;
    border: none;
    background: transparent;
}
QCheckBox {
    spacing: 9px;
    font-size: 13px;
    color: #1F2A30;
}
QCheckBox::indicator {
    width: 18px;
    height: 18px;
    border: 1px solid #B8B3A7;
    border-radius: 5px;
    background: #FFFFFF;
}
QCheckBox::indicator:hover {
    border-color: #2F6B5A;
}
QCheckBox::indicator:checked {
    background: #2F6B5A;
    border-color: #2F6B5A;
    image: url(:/icons/check-white.svg);
}
QCheckBox::indicator:disabled {
    background: #F0EEE8;
    border-color: #D5D0C4;
}
QFrame#card {
    background: #FFFFFF;
    border: 1px solid #E5E1D8;
    border-radius: 12px;
}
QFrame#clickableCard {
    background: #FFFFFF;
    border: 1px solid #E5E1D8;
    border-radius: 12px;
}
QFrame#clickableCard:hover {
    background: #FDFCFA;
    border-color: #B9C9C2;
}
QFrame#statCard {
    background: #FBFAF7;
    border: 1px solid #ECE8DF;
    border-radius: 10px;
}
QFrame#softCard {
    background: #FBFAF7;
    border: 1px solid #ECE8DF;
    border-radius: 10px;
}
QFrame#divider {
    background: #ECE8DF;
    border: none;
    max-height: 1px;
    min-height: 1px;
}
QFrame#sidebarDivider {
    background: #E5E1D8;
    border: none;
    max-height: 1px;
    min-height: 1px;
}
QFrame#dueBanner {
    background: #FEF6E9;
    border: 1px solid #F3D7B0;
    border-radius: 10px;
}
QFrame#quickCapture {
    background: #FFFFFF;
    border: 1px solid #E5E1D8;
    border-radius: 12px;
}
QLabel#emptyIcon {
    background: #E7F0EC;
    border-radius: 24px;
}
QFrame#toastFrame {
    background: #1F2A30;
    border-radius: 9px;
}
QFrame#toastFrame[kind="error"] {
    background: #8F1D14;
}
QLabel#toastLabel {
    color: #FFFFFF;
    font-size: 13px;
    font-weight: 500;
}
QFrame#itemRow {
    background: transparent;
    border: none;
}
QFrame#checklistCard {
    background: #FBFAF7;
    border: 1px solid #ECE8DF;
    border-radius: 10px;
}
QLabel#avatarCircle {
    background: #2F6B5A;
    color: #FFFFFF;
    border-radius: 18px;
    font-size: 14px;
    font-weight: 700;
}
QMenu {
    background: #FFFFFF;
    border: 1px solid #E5E1D8;
    border-radius: 8px;
    padding: 5px;
}
QMenu::item {
    padding: 7px 26px 7px 12px;
    border-radius: 5px;
    font-size: 13px;
    color: #1F2A30;
}
QMenu::item:selected {
    background: #F0EEE8;
}
QMenu::item:disabled {
    color: #8E9AA2;
}
QMenu::separator {
    height: 1px;
    background: #ECE8DF;
    margin: 5px 6px;
}
QMessageBox {
    background: #F6F4EF;
}
QMessageBox QPushButton {
    background: #FFFFFF;
    border: 1px solid #D5D0C4;
    border-radius: 7px;
    padding: 7px 16px;
    min-width: 72px;
    min-height: 20px;
}
QMessageBox QPushButton:hover {
    background: #F7F5F0;
}
QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 2px 2px 2px 0;
}
QScrollBar::handle:vertical {
    background: #D5D0C4;
    border-radius: 4px;
    min-height: 32px;
}
QScrollBar::handle:vertical:hover {
    background: #BDB7AA;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: transparent;
}
QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 0 2px 2px 2px;
}
QScrollBar::handle:horizontal {
    background: #D5D0C4;
    border-radius: 4px;
    min-width: 32px;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0px;
}
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    background: transparent;
}
)QSS");
}

} // namespace ork::ui::theme
