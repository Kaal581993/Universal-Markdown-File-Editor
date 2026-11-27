#include "aipanel.h"
#include "documentview.h"
#include "editor.h"
#include "mainwindow.h"
#include "markdownfile.h"
#include "network_fixture.h"

#include <KSyntaxHighlighting/Theme>
#include <QAbstractItemView>
#include <QAction>
#include <QCompleter>
#include <QComboBox>
#include <QDockWidget>
#include <QDir>
#include <QFile>
#include <QFileSystemModel>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QSet>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextLayout>
#include <QTreeView>
#include <qtermwidget.h>

namespace {
bool putFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}
QByteArray getFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.readAll();
}
QAction *actionNamed(MainWindow &window, const QString &name)
{
    for (auto *action : window.findChildren<QAction *>()) if (action->text() == name) return action;
    return nullptr;
}
}

class AppTest final : public QObject {
    Q_OBJECT
private slots:
    void utf8BomCrlfRoundTrip()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("नोट्स.md"));
        const QByteArray raw = QByteArray("\xEF\xBB\xBF") + QStringLiteral("# नमस्ते Garuda\r\n\r\n**Hello** 🌱\r\n").toUtf8();
        QVERIFY(putFile(path, raw));
        MarkdownFile file;
        QString error;
        QVERIFY2(readMarkdown(path, file, error), qPrintable(error));
        QVERIFY(file.utf8Bom);
        QVERIFY(file.crlf);
        QVERIFY(!file.text.contains(QChar('\r')));
        QCOMPARE(writeMarkdown(path, file, file.text, error), SaveResult::Saved);
        QCOMPARE(getFile(path), raw);
    }

    void rejectsInvalidAndBinaryFiles()
    {
        QTemporaryDir dir;
        MarkdownFile file;
        file.text = QStringLiteral("untouched");
        QString error;
        const QString path = dir.filePath(QStringLiteral("invalid.md"));
        for (const QByteArray &raw : {QByteArray("abc\0def", 7), QByteArray("\xFF\xFE"), QByteArray("unfinished\xE2\x82")}) {
            QVERIFY(putFile(path, raw));
            QVERIFY(!readMarkdown(path, file, error));
            QCOMPARE(file.text, QStringLiteral("untouched"));
            QVERIFY(!error.isEmpty());
        }
    }

    void preservesExternalChanges()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("external.cpp"));
        QVERIFY(putFile(path, "int original = 1;\n"));
        MarkdownFile file;
        QString error;
        QVERIFY(readMarkdown(path, file, error));
        QVERIFY(putFile(path, "int external = 2;\n"));
        QCOMPARE(writeMarkdown(path, file, QStringLiteral("int mine = 3;\n"), error), SaveResult::Conflict);
        QCOMPARE(getFile(path), QByteArray("int external = 2;\n"));
        QCOMPARE(writeMarkdown(path, file, QStringLiteral("int mine = 3;\n"), error, true), SaveResult::Saved);
        QCOMPARE(getFile(path), QByteArray("int mine = 3;\n"));
        QVERIFY(QFile::remove(path));
        QCOMPARE(writeMarkdown(path, file, QStringLiteral("x"), error), SaveResult::Conflict);
    }

    void failedSaveKeepsState()
    {
        QTemporaryDir dir;
        MarkdownFile file;
        file.text = QStringLiteral("original");
        QString error;
        QCOMPARE(writeMarkdown(dir.filePath(QStringLiteral("missing/file.md")), file, QStringLiteral("new"), error), SaveResult::Failed);
        QCOMPARE(file.text, QStringLiteral("original"));
        QVERIFY(file.path.isEmpty());
    }

    void headingsIgnoreCodeFences()
    {
        const auto headings = markdownHeadings(QStringLiteral("# Real\n\n````cpp\n# fake\n```\n# still fake\n````\n\nTitle\n=====\n## End ##\n"));
        QCOMPARE(headings.size(), 3);
        QCOMPARE(headings.at(0).text, QStringLiteral("Real"));
        QCOMPARE(headings.at(1).text, QStringLiteral("Title"));
        QCOMPARE(headings.at(2).text, QStringLiteral("End"));
        QCOMPARE(headings.at(2).line, 10);
    }

    void highlightsLanguagesAndFencedCode()
    {
        KSyntaxHighlighting::Repository repository;
        QVERIFY(repository.theme(QStringLiteral("Solarized Dark")).isValid());
        MarkdownEditor editor(&repository);
        const QStringList names{QStringLiteral("sample.cpp"), QStringLiteral("App.java"), QStringLiteral("main.rs"),
            QStringLiteral("app.tsx"), QStringLiteral("script.js"), QStringLiteral("style.css"), QStringLiteral("page.html"),
            QStringLiteral("data.json"), QStringLiteral("query.sql"), QStringLiteral("run.sh"), QStringLiteral("config.yaml")};
        for (const QString &name : names) {
            editor.setLanguageForFile(name);
            QVERIFY2(editor.languageName() != QStringLiteral("Plain Text"), qPrintable(name));
        }
        editor.setLanguageForFile(QStringLiteral("readme.md"));
        editor.setPlainText(QStringLiteral("# Heading\n\n```cpp\nconst auto answer = 42; // comment\n```\n"));
        QTRY_VERIFY(!editor.document()->findBlockByNumber(3).layout()->formats().isEmpty());
        const auto formats = editor.document()->findBlockByNumber(3).layout()->formats();
        QSet<QRgb> colors;
        for (const auto &format : formats) if (format.format.foreground().style() != Qt::NoBrush)
            colors.insert(format.format.foreground().color().rgba());
        QVERIFY(colors.size() >= 2);
    }

    void completionAndEditing()
    {
        KSyntaxHighlighting::Repository repository;
        MarkdownEditor editor(&repository);
        editor.setLanguageForFile(QStringLiteral("App.tsx"));
        QVERIFY(editor.completionWords().contains(QStringLiteral("useState")));
        editor.setLanguageForFile(QStringLiteral("Controller.java"));
        QVERIFY(editor.completionWords().contains(QStringLiteral("Micronaut")));
        editor.setLanguageForFile(QStringLiteral("main.cpp"));
        QVERIFY(editor.completionWords().contains(QStringLiteral("constexpr")));
        editor.show();
        editor.setFocus();
        editor.setPlainText(QStringLiteral("make_uni"));
        editor.moveCursor(QTextCursor::End);
        editor.showCompletions();
        auto *completer = editor.findChild<QCompleter *>();
        QVERIFY(completer);
        QVERIFY(completer->completionCount() > 0);
        QVERIFY(QMetaObject::invokeMethod(completer, "activated", Qt::DirectConnection, Q_ARG(QString, QStringLiteral("make_unique"))));
        QCOMPARE(editor.toPlainText(), QStringLiteral("make_unique"));
        completer->popup()->hide();
        editor.setLanguageForFile(QStringLiteral("notes.md"));
        editor.setPlainText(QStringLiteral("- [x] completed"));
        editor.moveCursor(QTextCursor::End);
        QTest::keyClick(&editor, Qt::Key_Return);
        QCOMPARE(editor.toPlainText(), QStringLiteral("- [x] completed\n- [ ] "));
        QTest::keyClick(&editor, Qt::Key_Return);
        QCOMPARE(editor.toPlainText(), QStringLiteral("- [x] completed\n"));
    }

    void tabsPreviewSearchAndThemes()
    {
        MainWindow window(false);
        window.showWelcome();
        window.show();
        auto *document = window.currentDocument();
        QVERIFY(document->editor()->isMarkdown());
        QVERIFY(document->preview()->toPlainText().contains(QStringLiteral("Markleaf")));
        document->editor()->setPlainText(QStringLiteral("one One one"));
        window.findChild<QLineEdit *>(QStringLiteral("findText"))->setText(QStringLiteral("one"));
        window.findChild<QLineEdit *>(QStringLiteral("replaceText"))->setText(QStringLiteral("oneone"));
        window.replaceAll();
        QCOMPARE(document->editor()->toPlainText(), QStringLiteral("oneone oneone oneone"));
        document->editor()->undo();
        QCOMPARE(document->editor()->toPlainText(), QStringLiteral("one One one"));
        window.findNext();
        QCOMPARE(document->editor()->textCursor().selectedText().toLower(), QStringLiteral("one"));
        for (const QString &theme : {QStringLiteral("Light"), QStringLiteral("Dark"), QStringLiteral("Solarized Dark"), QStringLiteral("Follow system")}) {
            window.setAppearance(theme);
            QCOMPARE(window.appearanceName(), theme);
        }
        window.setAppearance(QStringLiteral("Solarized Dark"));
        QCOMPARE(document->editor()->palette().color(QPalette::Base), QColor(QStringLiteral("#002b36")));
        QCOMPARE(document->preview()->palette().color(QPalette::Base), QColor(QStringLiteral("#002b36")));
        QCOMPARE(window.findChild<QTreeView *>(QStringLiteral("projectExplorer"))->palette().color(QPalette::Base), QColor(QStringLiteral("#002b36")));
        window.newDocument(QStringLiteral("main.cpp"));
        QVERIFY(!window.currentDocument()->editor()->isMarkdown());
        QCOMPARE(window.currentDocument()->mode(), 0);
        QVERIFY(!window.findChild<QComboBox *>(QStringLiteral("viewMode"))->isEnabled());
        QVERIFY(!window.findChild<QTermWidget *>());
        QVERIFY(!window.findChild<AiPanel *>());
        QVERIFY(actionNamed(window, QStringLiteral("Local AI assistant")));
        actionNamed(window, QStringLiteral("Local AI assistant"))->trigger();
        QVERIFY(window.findChild<AiPanel *>());
        QVERIFY(window.findChild<QLabel *>(QStringLiteral("aiStatus"))->text().startsWith(QStringLiteral("Idle")));
    }

    void localAiLimitsAndStreamTokens()
    {
        const auto cpu = localAiRequest(true, QStringLiteral("test"), QString(9000, QChar('q')), QString(20000, QChar('c')), false);
        const auto options = cpu.value(QStringLiteral("options")).toObject();
        QCOMPARE(options.value(QStringLiteral("num_thread")).toInt(), 2);
        QCOMPARE(options.value(QStringLiteral("num_gpu")).toInt(), 0);
        QCOMPARE(options.value(QStringLiteral("num_ctx")).toInt(), 2048);
        QCOMPARE(options.value(QStringLiteral("num_predict")).toInt(), 512);
        QCOMPARE(cpu.value(QStringLiteral("keep_alive")).toInt(), 0);
        QVERIFY(cpu.value(QStringLiteral("messages")).toArray().last().toObject().value(QStringLiteral("content")).toString().size() < 12100);
        QCOMPARE(localAiToken(QJsonObject{{"message", QJsonObject{{"content", "hello"}}}}, true), QStringLiteral("hello"));
        QCOMPARE(localAiToken(QJsonObject{{"choices", QJsonArray{QJsonObject{{"delta", QJsonObject{{"content", "world"}}}}}}}, false), QStringLiteral("world"));
    }

    void guiSaveConflictAndCancelClose()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("notes.md"));
        QVERIFY(putFile(path, "# Original\n"));
        MainWindow window(false);
        QVERIFY(window.openFile(path));
        QVERIFY(window.openFile(path));
        QCOMPARE(window.findChild<QTabWidget *>(QStringLiteral("documentTabs"))->count(), 1);
        auto *document = window.currentDocument();
        document->editor()->moveCursor(QTextCursor::End);
        document->editor()->insertPlainText(QStringLiteral("Saved from GUI\n"));
        QVERIFY(window.saveDocument(document));
        QVERIFY(getFile(path).contains("Saved from GUI"));
        QVERIFY(!document->editor()->document()->isModified());
        document->editor()->insertPlainText(QStringLiteral("My unsaved edit\n"));
        QVERIFY(putFile(path, "# External change\n"));
        QTimer::singleShot(0, [] {
            if (auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) dialog->button(QMessageBox::Cancel)->click();
        });
        QVERIFY(!window.saveDocument(document));
        QCOMPARE(getFile(path), QByteArray("# External change\n"));
        QVERIFY(document->editor()->document()->isModified());
        window.show();
        QTimer::singleShot(0, [] {
            if (auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) dialog->button(QMessageBox::Cancel)->click();
        });
        QVERIFY(!window.close());
        QVERIFY(window.isVisible());
        QTimer::singleShot(0, [] {
            if (auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) dialog->button(QMessageBox::Discard)->click();
        });
        QVERIFY(window.close());
    }

    void projectExplorerLoadsOnlyOnRequest()
    {
        MainWindow window(false);
        QVERIFY(!window.findChild<QFileSystemModel *>());
        QTemporaryDir dir;
        QVERIFY(putFile(dir.filePath(QStringLiteral("hello.cpp")), "int main() {}\n"));
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("node_modules")));
        window.openProject(dir.path());
        auto *tree = window.findChild<QTreeView *>(QStringLiteral("projectExplorer"));
        QVERIFY(tree && tree->model());
        QTRY_COMPARE(tree->model()->rowCount(tree->rootIndex()), 1);
        QCOMPARE(tree->model()->index(0, 0, tree->rootIndex()).data().toString(), QStringLiteral("hello.cpp"));
    }

    void terminalRunsNativeShell()
    {
        QTermWidget terminal(0);
        terminal.setTerminalFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        terminal.setShellProgram(QStringLiteral("/bin/sh"));
        terminal.setArgs({QStringLiteral("-c"), QStringLiteral("printf 'markleaf-terminal-ok\\n'")});
        terminal.setHistorySize(1000);
        QSignalSpy finished(&terminal, &QTermWidget::finished);
        QSignalSpy data(&terminal, &QTermWidget::receivedData);
        terminal.startShellProgram();
        QTRY_VERIFY_WITH_TIMEOUT(!finished.isEmpty(), 4000);
        QString output;
        for (const auto &arguments : data) output += arguments.first().toString();
        QVERIFY2(output.contains(QStringLiteral("markleaf-terminal-ok")), qPrintable(output));
    }

    void aiStreams_data()
    {
        QTest::addColumn<bool>("ollama");
        QTest::newRow("Ollama NDJSON") << true;
        QTest::newRow("llama.cpp SSE") << false;
    }

    void aiStreams()
    {
        QFETCH(bool, ollama);
        FixtureNetwork network;
        AiPanel panel(false, nullptr, &network);
        panel.setContextProvider([] { return QStringLiteral("context fixture"); });
        panel.findChild<QComboBox *>(QStringLiteral("aiProvider"))->setCurrentIndex(ollama ? 0 : 1);
        network.nextChunks = {ollama ? QByteArray("{\"models\":[{\"name\":\"fixture-model\"}]}")
                                     : QByteArray("{\"data\":[{\"id\":\"fixture-model\"}]}")};
        panel.findChild<QPushButton *>(QStringLiteral("listAiModels"))->click();
        auto *model = panel.findChild<QComboBox *>(QStringLiteral("aiModel"));
        QTRY_COMPARE(model->count(), 1);
        QCOMPARE(model->currentText(), QStringLiteral("fixture-model"));
        const QByteArray frame = ollama ? QStringLiteral("{\"message\":{\"content\":\"Hello 🌱\"}}\n{\"done\":true}\n").toUtf8()
            : QStringLiteral("data: {\"choices\":[{\"delta\":{\"content\":\"Hello 🌱\"}}]}\n\ndata: [DONE]\n\n").toUtf8();
        network.nextChunks = {frame.left(11), frame.mid(11, frame.size() - 15), frame.right(4)};
        panel.findChild<QPlainTextEdit *>(QStringLiteral("aiPrompt"))->setPlainText(QStringLiteral("Explain this"));
        auto *ask = panel.findChild<QPushButton *>(QStringLiteral("askAi"));
        auto *status = panel.findChild<QLabel *>(QStringLiteral("aiStatus"));
        ask->click();
        QTRY_VERIFY(ask->isEnabled());
        QCOMPARE(panel.findChild<QTextBrowser *>(QStringLiteral("aiAnswer"))->toPlainText(), QStringLiteral("Hello 🌱"));
        QVERIFY(status->text().startsWith(QStringLiteral("Done")));
        QVERIFY(!network.lastBody.contains("context fixture"));
        QCOMPARE(network.lastUrl.path(), ollama ? QStringLiteral("/api/chat") : QStringLiteral("/v1/chat/completions"));
        if (ollama) {
            network.nextChunks = {QByteArray("{\"error\":\"fixture model missing\"}\n")};
            ask->click();
            QTRY_VERIFY(ask->isEnabled());
            QVERIFY(status->text().startsWith(QStringLiteral("Server error:")));
            network.nextChunks = {frame};
            ask->click();
            panel.findChild<QPushButton *>(QStringLiteral("stopAi"))->click();
            QVERIFY(ask->isEnabled());
            QCOMPARE(status->text(), QStringLiteral("Stopped."));
        }
        const int before = network.requests;
        panel.findChild<QLineEdit *>(QStringLiteral("aiServer"))->setText(QStringLiteral("https://example.com"));
        ask->click();
        QCOMPARE(network.requests, before);
        QVERIFY(status->text().contains(QStringLiteral("local HTTP server")));
    }
};

QTEST_MAIN(AppTest)
#include "app_test.moc"
