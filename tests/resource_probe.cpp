#include "mainwindow.h"
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QTimer>
#include <time.h>
#include <unistd.h>

namespace {
double cpuSeconds()
{
    timespec value{};
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &value);
    return value.tv_sec + value.tv_nsec / 1e9;
}
QByteArray contents(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.readAll();
}
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("MarkleafResourceProbe"));
    app.setOrganizationName(QStringLiteral("MarkleafTests"));
    const QString root = app.arguments().size() > 1 ? app.arguments().at(1) : QDir::currentPath();
    if (!QFileInfo::exists(root + QStringLiteral("/src/editor.cpp"))) return 1;
    MainWindow window(false);
    window.openProject(root);
    window.openFile(root + QStringLiteral("/src/editor.cpp"));
    window.show();
    int imageFailures = 0;
    const auto capture = [&window, root, &imageFailures](const QString &name) {
        const QString path = root + QStringLiteral("/review/") + name;
        if (!window.grab().save(path)) ++imageFailures;
        QTextStream(stdout) << "GUI capture: " << path << Qt::endl;
    };
    QTimer::singleShot(900, &window, [&] { capture(QStringLiteral("markleaf-code.png")); window.showWelcome(); });
    QTimer::singleShot(1400, &window, [&] { capture(QStringLiteral("markleaf-markdown.png")); });
    QElapsedTimer idle;
    double initialCpu = 0;
    QTimer::singleShot(2000, &window, [&] { idle.start(); initialCpu = cpuSeconds(); });
    QTimer::singleShot(7000, &window, [&] {
        const double milliseconds = idle.nsecsElapsed() / 1e6;
        const double cpuMs = (cpuSeconds() - initialCpu) * 1000;
        QTextStream out(stdout);
        out << "Measurement: offscreen native GUI; C++ file, Markdown preview, project explorer; AI and terminal unopened\n";
        out << "Sample wall time: " << milliseconds << " ms\nIdle CPU time: " << cpuMs << " ms\n";
        out << "Idle CPU (one core): " << cpuMs / milliseconds * 100 << "%\n";
        for (const auto &line : contents(QStringLiteral("/proc/self/status")).split('\n'))
            if (line.startsWith("VmRSS:") || line.startsWith("VmHWM:") || line.startsWith("Threads:")) out << line << '\n';
        for (const auto &line : contents(QStringLiteral("/proc/self/smaps_rollup")).split('\n'))
            if (line.startsWith("Pss:") || line.startsWith("Private_Clean:") || line.startsWith("Private_Dirty:")) out << line << '\n';
        QStringList gpuDevices;
        for (const QString &fd : QDir(QStringLiteral("/proc/self/fd")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot)) {
            const QString target = QFileInfo(QStringLiteral("/proc/self/fd/") + fd).symLinkTarget();
            if (target.startsWith(QStringLiteral("/dev/dri/")) || target.startsWith(QStringLiteral("/dev/nvidia"))) gpuDevices.append(target);
        }
        out << "GPU device descriptors: " << (gpuDevices.isEmpty() ? QStringLiteral("none") : gpuDevices.join(QChar(','))) << '\n';
        out << "Child processes: " << contents(QStringLiteral("/proc/self/task/%1/children").arg(getpid())).trimmed() << '\n';
        out << "Screenshots are Qt widget captures; desktop compositor and model resource use are excluded.\n";
        out.flush();
        for (auto *action : window.findChildren<QAction *>())
            if (action->text() == QStringLiteral("Local AI assistant")) { action->trigger(); break; }
        QTimer::singleShot(250, &window, [&] {
            capture(QStringLiteral("markleaf-ai.png"));
            app.exit(imageFailures ? 1 : 0);
        });
    });
    return app.exec();
}
