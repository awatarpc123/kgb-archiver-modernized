// mainwindow.h - the main window: a file manager (like Form1.h of the Windows program) that also opens archives.
#pragma once
#include <QFileInfo>
#include <QMainWindow>
#include <QVector>
#include "filelist.h"
#include "operations.h"

class QAction;
class QActionGroup;
class QComboBox;
class QFileSystemModel;
class QLabel;
class QMenu;
class QModelIndex;
class QSplitter;
class QToolBar;
class QToolButton;
class QTreeView;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // a directory or an archive
    void openPath(const QString &path);
    bool openArchive(const QString &path, const QString &password = QString());
    void showDirectory(const QString &dir, bool addToHistory = true);
    void goToText(const QString &text);
    bool inArchive() const { return m_inArchive; }
    QString currentDirectory() const { return m_dir; }
    const Ops::OpenedArchive &archive() const { return m_arch; }
    FileList *fileList() const { return m_list; }

    // actions (also used by the tests and the screenshot harness)
    void newArchive(const QStringList &files = QStringList());
    void extractSelection();
    void testArchive();
    void showInformation();
    void showProperties();
    void showOptions();
    void selectColumns();
    void refresh();
    QMenu *menu(int index) const;
    QMenu *createContextMenu();
    void refreshIcons();
    void retranslateStatus();

protected:
    void closeEvent(QCloseEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    bool eventFilter(QObject *obj, QEvent *e) override;

public slots:
    void onAddressEntered();
    void onTreeClicked(const QModelIndex &idx);
    void onRowActivated(const FileRow &row);
    void onSelectionChanged();
    void onFilesDropped(const QStringList &paths, const QString &targetDir);
    void goBack();
    void goForward();
    void goUp();
    void openArchiveDialog();
    void cutSelection();
    void copySelection();
    void pasteClipboard();
    void deleteSelection();
    void renameSelection();
    void newFolder();
    void enterPassword();
    void showAbout();

private:
    struct Location {
        bool archive = false;
        QString path;		// directory, or the archive
        QString inner;		// directory inside the archive
    };
    void buildActions();
    void buildMenus();
    void buildUi();
    void applySettings();
    void saveLayout();
    void navigate(const Location &loc, bool addToHistory);
    void listDirectory();
    void listArchive();
    void updateAddress();
    void updateActions();
    void updateStatus();
    void updateTitle();
    void setStatus(const QString &text);
    void syncTree();
    void rebuildRecentMenu();
    void setThemeMode(int mode);
    QStringList selectedPaths() const;
    QStringList selectedArchivePaths() const;
    kgbeng::Entry entryFor(const QString &path) const;
    bool clipboardHasFiles() const;
    void copyToClipboard(bool cut);
    FileRow makeRow(const QFileInfo &fi) const;

    // state
    bool m_inArchive = false;
    QString m_dir;
    Ops::OpenedArchive m_arch;
    QString m_inner;
    QVector<Location> m_back, m_forward;
    Location m_current;
    QStringList m_groupTitles;

    // widgets
    QComboBox *m_address = nullptr;
    QToolButton *m_btnBack = nullptr, *m_btnForward = nullptr, *m_btnUp = nullptr;
    QSplitter *m_split = nullptr;
    QTreeView *m_tree = nullptr;
    QFileSystemModel *m_fsModel = nullptr;
    FileList *m_list = nullptr;
    QToolBar *m_bar = nullptr;
    QLabel *m_statusLeft = nullptr, *m_statusRight = nullptr;
    QMenu *m_menus[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    QMenu *m_recentMenu = nullptr;

    // actions
    QAction *aNew, *aOpen, *aExit, *aNewFolder, *aCut, *aCopy, *aPaste, *aDelete, *aRename, *aExtract, *aTest, *aSelectAll, *aPassword;
    QAction *aTree, *aHidden, *aColumns, *aInfo, *aProps, *aRefresh, *aOptions, *aHome, *aAbout;
    QAction *aThemeSystem, *aThemeLight, *aThemeDark;
    QAction *aBack, *aForward, *aUp, *aGo;
    bool m_cutClipboard = false;
};
