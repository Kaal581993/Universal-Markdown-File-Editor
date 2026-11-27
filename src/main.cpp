#include "mainwindow.h"

#include <QApplication>
#include <QFileInfo>
#include <QFont>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Markleaf"));
    app.setOrganizationName(QStringLiteral("Markleaf"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));
    app.setDesktopFileName(QStringLiteral("io.github.markleaf.Markleaf"));
    QFont font = app.font();
    if (font.pointSizeF() < 10) { font.setPointSize(10); app.setFont(font); }
    MainWindow window;
    const QStringList paths = app.arguments().mid(1);
    for (const QString &path : paths) {
        if (QFileInfo(path).isDir()) window.openProject(path);
        else window.openFile(path);
    }
    if (!window.currentDocument()) window.showWelcome();
    window.show();
    return app.exec();
}
