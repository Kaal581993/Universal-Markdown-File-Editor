#include "mainwindow.h"
#include "documentview.h"

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QTabWidget>
#include <qtermwidget.h>

void MainWindow::setAppearance(const QString &name)
{
    const QStringList allowed{QStringLiteral("Follow system"), QStringLiteral("Solarized Dark"), QStringLiteral("Dark"), QStringLiteral("Light")};
    appearance_ = allowed.contains(name) ? name : QStringLiteral("Solarized Dark");
    applyAppearance();
}

void MainWindow::applyAppearance()
{
    if (applyingAppearance_) return;
    applyingAppearance_ = true;
    QPalette p = systemPalette_;
    const bool solarized = appearance_ == QStringLiteral("Solarized Dark");
    dark_ = appearance_ == QStringLiteral("Dark") || solarized
        || (appearance_ == QStringLiteral("Follow system") && p.color(QPalette::Window).lightness() < 128);
    if (appearance_ != QStringLiteral("Follow system")) {
        const QColor window = solarized ? QColor("#073642") : dark_ ? QColor("#252a31") : QColor("#f1f3f2");
        const QColor base = solarized ? QColor("#002b36") : dark_ ? QColor("#1e2228") : QColor("#ffffff");
        const QColor text = solarized ? QColor("#93a1a1") : dark_ ? QColor("#e0e6e7") : QColor("#263733");
        const QColor accent = solarized ? QColor("#2aa198") : dark_ ? QColor("#57bfa3") : QColor("#167f69");
        p.setColor(QPalette::Window, window);
        p.setColor(QPalette::Base, base);
        p.setColor(QPalette::AlternateBase, window);
        p.setColor(QPalette::Button, window);
        p.setColor(QPalette::WindowText, text);
        p.setColor(QPalette::Text, text);
        p.setColor(QPalette::ButtonText, text);
        p.setColor(QPalette::Highlight, accent);
        p.setColor(QPalette::HighlightedText, dark_ ? QColor("#002b36") : QColor("#ffffff"));
        p.setColor(QPalette::Link, accent);
        p.setColor(QPalette::PlaceholderText, dark_ ? QColor("#657b83") : QColor("#677772"));
        p.setColor(QPalette::ToolTipBase, window);
        p.setColor(QPalette::ToolTipText, text);
        p.setColor(QPalette::Disabled, QPalette::Text, dark_ ? QColor("#657b83") : QColor("#8b9491"));
        p.setColor(QPalette::Disabled, QPalette::ButtonText, p.color(QPalette::Disabled, QPalette::Text));
    }
    qApp->setPalette(p);
    setPalette(p);
    const QString border = dark_ ? (solarized ? QStringLiteral("#154653") : QStringLiteral("#353c44")) : QStringLiteral("#dce3df");
    setStyleSheet(QStringLiteral(
        "QMainWindow { background: palette(window); }"
        "QToolBar { spacing: 5px; padding: 8px; border: 0; border-bottom: 1px solid %1; }"
        "QToolButton { padding: 6px 8px; border-radius: 4px; }"
        "QTabBar::tab { padding: 10px 18px; min-width: 100px; }"
        "QTabWidget::pane { border: 0; }"
        "QLabel#paneLabel { font-size: 9pt; font-weight: 600; color: palette(placeholder-text); border-bottom: 1px solid %1; }"
        "QDockWidget { font-weight: 500; } QDockWidget::title { padding: 9px 12px; }"
        "QTreeView, QTreeWidget { border: 0; } QTreeView::item { padding: 3px; }"
        "QLineEdit, QComboBox { padding: 5px; } QPushButton { padding: 5px 10px; }"
        "QStatusBar { padding: 3px; border-top: 1px solid %1; font-size: 9pt; }"
        "QSplitter::handle { background: %1; }").arg(border));
    for (int index = 0; index < tabs_->count(); ++index)
        qobject_cast<DocumentView *>(tabs_->widget(index))->setAppearance(solarized ? appearance_ : QString(), dark_);
    for (auto *action : findChildren<QAction *>()) {
        if (action->isCheckable() && action->data().canConvert<QString>() && !action->data().toString().isEmpty())
            action->setChecked(action->data().toString() == appearance_);
    }
    if (terminal_) terminal_->setColorScheme(solarized ? QStringLiteral("Solarized") : dark_ ? QStringLiteral("BreezeModified") : QStringLiteral("SolarizedLight"));
    applyingAppearance_ = false;
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange && !applyingAppearance_) {
        systemPalette_ = qApp->palette();
        if (appearance_ == QStringLiteral("Follow system")) applyAppearance();
    }
}
