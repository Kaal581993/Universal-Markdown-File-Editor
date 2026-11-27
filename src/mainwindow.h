#pragma once

#include <QMainWindow>
#include <QPalette>
#include <QTimer>
#include <KSyntaxHighlighting/Repository>

class DocumentView;
class AiPanel;
class QTabWidget;
class QTreeView;
class QTreeWidget;
class QFileSystemModel;
class QSortFilterProxyModel;
class QDockWidget;
class QTermWidget;
class QLineEdit;
class QCheckBox;
class QComboBox;
class QLabel;
class QMenu;
class QVBoxLayout;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(bool persistSettings = true, QWidget *parent = nullptr);
    ~MainWindow() override;
    DocumentView *currentDocument() const;
    DocumentView *newDocument(const QString &name = QString());
    bool openFile(const QString &path);
    void openProject(const QString &path);
    void showWelcome();
    void setAppearance(const QString &name);
    QString appearanceName() const { return appearance_; }
    bool saveDocument(DocumentView *document, bool saveAs = false);
    void findNext(bool previous = false);
    void replaceAll();
protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void changeEvent(QEvent *event) override;
private:
    void buildActions();
    void buildPanels();
    void buildFindBar(QVBoxLayout *layout);
    void chooseFiles();
    void chooseProject();
    void chooseNewCodeFile();
    void closeTab(int index);
    bool confirmClose(DocumentView *document);
    void onCurrentChanged();
    void updateDocumentLabel(DocumentView *document);
    void updateStatus();
    void updateOutline();
    void updateRecentMenu();
    void exportHtml();
    void printDocument();
    void showFind();
    void replaceOne();
    void showTerminal();
    void closeTerminal();
    void showAi();
    void createProjectFile();
    void revealCurrentFile();
    void applyAppearance();
    KSyntaxHighlighting::Repository repository_;
    QTabWidget *tabs_ = nullptr;
    QTreeView *projectTree_ = nullptr;
    QTreeWidget *outline_ = nullptr;
    QFileSystemModel *fileModel_ = nullptr;
    QSortFilterProxyModel *fileProxy_ = nullptr;
    QDockWidget *projectDock_ = nullptr;
    QDockWidget *outlineDock_ = nullptr;
    QDockWidget *terminalDock_ = nullptr;
    QDockWidget *aiDock_ = nullptr;
    QTermWidget *terminal_ = nullptr;
    AiPanel *aiPanel_ = nullptr;
    QWidget *findBar_ = nullptr;
    QLineEdit *find_ = nullptr;
    QLineEdit *replace_ = nullptr;
    QCheckBox *caseSensitive_ = nullptr;
    QLabel *findStatus_ = nullptr;
    QLabel *position_ = nullptr;
    QLabel *fileStatus_ = nullptr;
    QComboBox *mode_ = nullptr;
    QMenu *recentMenu_ = nullptr;
    QTimer statusTimer_;
    QPalette systemPalette_;
    QString projectPath_;
    QString lastDirectory_;
    QString appearance_ = QStringLiteral("Solarized Dark");
    QStringList recentFiles_;
    int untitledCounter_ = 0;
    bool dark_ = true;
    bool persistSettings_ = true;
    bool applyingAppearance_ = false;
};
