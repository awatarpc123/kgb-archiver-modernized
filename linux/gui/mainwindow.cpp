#include "mainwindow.h"
#include "dialogs.h"
#include "extractdialog.h"
#include "newarchivedialog.h"
#include "optionsdialog.h"
#include "theme.h"
#include "util.h"
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileSystemModel>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPushButton>
#include <QSplitter>
#include <QStatusBar>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>
#include <set>

namespace {

// icons of the directory tree from the theme of the program
class TreeIcons : public QFileIconProvider {
public:
    QIcon icon(const QFileInfo &fi) const override
    {
        if (fi.isDir())
            return Theme::instance().folderIcon();
        return Theme::instance().fileIcon(QMimeDatabase().mimeTypeForFile(fi, QMimeDatabase::MatchExtension), false, Util::isArchiveName(fi.fileName()));
    }
    QIcon icon(IconType t) const override
    {
        return t == Folder ? Theme::instance().folderIcon() : Theme::instance().icon(QStringLiteral("mt-file"));
    }
};

bool copyRecursive(const QString &src, const QString &dstDir, QString *newPath)
{
    QFileInfo si(src);
    QString dst = dstDir + QLatin1Char('/') + Util::uniqueName(dstDir, si.fileName());
    if (newPath)
        *newPath = dst;
    if (si.isSymLink() || si.isFile()) {
        if (si.isSymLink() && !si.exists()) {
            QString target = si.symLinkTarget();
            return QFile::link(target, dst);
        }
        return QFile::copy(src, dst);
    }
    if (!QDir().mkdir(dst))
        return false;
    QDirIterator it(src, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    bool ok = true;
    while (it.hasNext()) {
        it.next();
        ok = copyRecursive(it.filePath(), dst, nullptr) && ok;
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }
    QFile::setPermissions(dst, si.permissions());
    return ok;
}

}	// namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("KGB Archiver"));
    setWindowIcon(QIcon::fromTheme(QStringLiteral("kgb-archiver"), QIcon(QStringLiteral(":/icons/hicolor/128x128/apps/kgb-archiver.png"))));
    setAcceptDrops(true);
    m_groupTitles = {tr("Directories"), tr("Archives"), tr("Files")};
    buildActions();
    buildUi();
    buildMenus();
    applySettings();
    connect(&Theme::instance(), &Theme::changed, this, &MainWindow::refreshIcons);
    refreshIcons();
    setStatus(tr("Ready"));
    resize(900, 600);
}

MainWindow::~MainWindow() {}

//---------------------------------------------------------------------------------------------------------------
// construction
//---------------------------------------------------------------------------------------------------------------

void MainWindow::buildActions()
{
    auto mk = [this](const QString &text, const QKeySequence &key = QKeySequence()) {
        QAction *a = new QAction(text, this);
        if (!key.isEmpty())
            a->setShortcut(key);
        return a;
    };
    aNew = mk(tr("New archive"), QKeySequence::New);
    aOpen = mk(tr("Open archive"), QKeySequence::Open);
    aExit = mk(tr("Exit"), QKeySequence::Quit);
    aNewFolder = mk(tr("New folder"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
    aCut = mk(tr("Cut"), QKeySequence::Cut);
    aCopy = mk(tr("Copy"), QKeySequence::Copy);
    aPaste = mk(tr("Paste"), QKeySequence::Paste);
    aDelete = mk(tr("Delete"), QKeySequence::Delete);
    aRename = mk(tr("Rename"), QKeySequence(Qt::Key_F2));
    aExtract = mk(tr("Extract"), QKeySequence(Qt::CTRL | Qt::Key_E));
    aTest = mk(tr("Test"), QKeySequence(Qt::CTRL | Qt::Key_T));
    aSelectAll = mk(tr("Select all"), QKeySequence::SelectAll);
    aPassword = mk(tr("Enter password..."));
    aTree = mk(tr("Directory tree"));
    aTree->setCheckable(true);
    aHidden = mk(tr("Show hidden files"), QKeySequence(Qt::CTRL | Qt::Key_H));
    aHidden->setCheckable(true);
    aColumns = mk(tr("Select columns"));
    aInfo = mk(tr("Information"), QKeySequence(Qt::CTRL | Qt::Key_I));
    aProps = mk(tr("Properties"), QKeySequence(Qt::ALT | Qt::Key_Return));
    aRefresh = mk(tr("Refresh"), QKeySequence::Refresh);
    aOptions = mk(tr("Options"), QKeySequence(Qt::CTRL | Qt::Key_Comma));
    aHome = mk(tr("Project page"));
    aAbout = mk(tr("About"), QKeySequence::HelpContents);
    aAbout->setShortcut(QKeySequence(Qt::Key_F1));
    aThemeSystem = mk(tr("System"));
    aThemeLight = mk(tr("Light"));
    aThemeDark = mk(tr("Dark"));
    for (QAction *a : {aThemeSystem, aThemeLight, aThemeDark})
        a->setCheckable(true);
    aBack = mk(tr("Back"), QKeySequence(Qt::ALT | Qt::Key_Left));
    aForward = mk(tr("Forward"), QKeySequence(Qt::ALT | Qt::Key_Right));
    aUp = mk(tr("Up"), QKeySequence(Qt::ALT | Qt::Key_Up));
    aGo = mk(tr("Go"));

    connect(aNew, &QAction::triggered, this, [this]() { newArchive(); });
    connect(aOpen, &QAction::triggered, this, &MainWindow::openArchiveDialog);
    connect(aExit, &QAction::triggered, this, &QWidget::close);
    connect(aNewFolder, &QAction::triggered, this, &MainWindow::newFolder);
    connect(aCut, &QAction::triggered, this, &MainWindow::cutSelection);
    connect(aCopy, &QAction::triggered, this, &MainWindow::copySelection);
    connect(aPaste, &QAction::triggered, this, &MainWindow::pasteClipboard);
    connect(aDelete, &QAction::triggered, this, &MainWindow::deleteSelection);
    connect(aRename, &QAction::triggered, this, &MainWindow::renameSelection);
    connect(aExtract, &QAction::triggered, this, &MainWindow::extractSelection);
    connect(aTest, &QAction::triggered, this, &MainWindow::testArchive);
    connect(aSelectAll, &QAction::triggered, this, [this]() { m_list->selectAll(); });
    connect(aPassword, &QAction::triggered, this, &MainWindow::enterPassword);
    connect(aTree, &QAction::toggled, this, [this](bool on) {
        m_tree->setVisible(on);
        Util::settings().setValue(QStringLiteral("View/showTree"), on);
    });
    connect(aHidden, &QAction::toggled, this, [this](bool on) {
        Util::settings().setValue(QStringLiteral("FileManager/showHidden"), on);
        applySettings();
        refresh();
    });
    connect(aColumns, &QAction::triggered, this, &MainWindow::selectColumns);
    connect(aInfo, &QAction::triggered, this, &MainWindow::showInformation);
    connect(aProps, &QAction::triggered, this, &MainWindow::showProperties);
    connect(aRefresh, &QAction::triggered, this, &MainWindow::refresh);
    connect(aOptions, &QAction::triggered, this, &MainWindow::showOptions);
    connect(aHome, &QAction::triggered, this, []() { QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/awatarpc123/kgb-archiver-modernized"))); });
    connect(aAbout, &QAction::triggered, this, &MainWindow::showAbout);
    connect(aThemeSystem, &QAction::triggered, this, [this]() { setThemeMode(Theme::System); });
    connect(aThemeLight, &QAction::triggered, this, [this]() { setThemeMode(Theme::Light); });
    connect(aThemeDark, &QAction::triggered, this, [this]() { setThemeMode(Theme::Dark); });
    connect(aBack, &QAction::triggered, this, &MainWindow::goBack);
    connect(aForward, &QAction::triggered, this, &MainWindow::goForward);
    connect(aUp, &QAction::triggered, this, &MainWindow::goUp);
    connect(aGo, &QAction::triggered, this, &MainWindow::onAddressEntered);
    auto *grp = new QActionGroup(this);
    for (QAction *a : {aThemeSystem, aThemeLight, aThemeDark})
        grp->addAction(a);
    for (QAction *a : findChildren<QAction *>())
        a->setShortcutContext(Qt::WindowShortcut);
}

void MainWindow::buildUi()
{
    QWidget *central = new QWidget;
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(8, 4, 8, 0);
    root->setSpacing(6);

    // address bar
    auto *ab = new QHBoxLayout;
    ab->setSpacing(2);
    auto tool = [this](QAction *a) {
        QToolButton *b = new QToolButton;
        b->setDefaultAction(a);
        b->setToolButtonStyle(Qt::ToolButtonIconOnly);
        b->setIconSize(QSize(22, 22));
        b->setAutoRaise(true);
        return b;
    };
    m_btnBack = tool(aBack);
    m_btnForward = tool(aForward);
    m_btnUp = tool(aUp);
    ab->addWidget(m_btnBack);
    ab->addWidget(m_btnForward);
    ab->addSpacing(8);
    ab->addWidget(m_btnUp);
    ab->addSpacing(6);
    m_address = new QComboBox;
    m_address->setEditable(true);
    m_address->setInsertPolicy(QComboBox::NoInsert);
    m_address->setMaxCount(20);
    ab->addWidget(m_address, 1);
    QToolButton *go = new QToolButton;
    go->setDefaultAction(aGo);
    go->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    go->setIconSize(QSize(20, 20));
    go->setAutoRaise(true);
    ab->addWidget(go);
    root->addLayout(ab);
    connect(m_address->lineEdit(), &QLineEdit::returnPressed, this, &MainWindow::onAddressEntered);
    connect(m_address, QOverload<int>::of(&QComboBox::activated), this, [this](int) { onAddressEntered(); });

    // action bar, tree and list
    auto *body = new QHBoxLayout;
    body->setSpacing(4);
    m_bar = new QToolBar;
    m_bar->setOrientation(Qt::Vertical);
    m_bar->setMovable(false);
    m_bar->setIconSize(QSize(24, 24));
    m_bar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_bar->addAction(aNew);
    m_bar->addAction(aOpen);
    m_bar->addSeparator();
    m_bar->addAction(aCut);
    m_bar->addAction(aCopy);
    m_bar->addAction(aPaste);
    m_bar->addSeparator();
    m_bar->addAction(aExtract);
    m_bar->addAction(aTest);
    m_bar->addSeparator();
    m_bar->addAction(aDelete);
    body->addWidget(m_bar);

    m_split = new QSplitter(Qt::Horizontal);
    m_split->setChildrenCollapsible(false);
    m_fsModel = new QFileSystemModel(this);
    m_fsModel->setIconProvider(new TreeIcons);
    m_fsModel->setRootPath(QDir::rootPath());
    m_tree = new QTreeView;
    m_tree->setModel(m_fsModel);
    m_tree->setHeaderHidden(true);
    for (int c = 1; c < m_fsModel->columnCount(); c++)
        m_tree->setColumnHidden(c, true);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setIconSize(QSize(18, 18));
    m_tree->setIndentation(16);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->setMinimumWidth(120);
    m_split->addWidget(m_tree);
    m_list = new FileList;
    m_split->addWidget(m_list);
    m_split->setStretchFactor(0, 0);
    m_split->setStretchFactor(1, 1);
    m_split->setSizes({210, 620});
    body->addWidget(m_split, 1);
    root->addLayout(body, 1);
    setCentralWidget(central);

    m_statusLeft = new QLabel;
    m_statusRight = new QLabel;
    statusBar()->addWidget(m_statusLeft, 1);
    statusBar()->addPermanentWidget(m_statusRight);
    statusBar()->setSizeGripEnabled(false);

    connect(m_tree, &QTreeView::clicked, this, &MainWindow::onTreeClicked);
    connect(m_list, &FileList::rowActivated, this, &MainWindow::onRowActivated);
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, &MainWindow::onSelectionChanged);
    connect(m_list, &FileList::filesDropped, this, &MainWindow::onFilesDropped);
    connect(m_list, &FileList::contextRequested, this, [this](const QPoint &p) {
        QMenu *m = createContextMenu();
        m->exec(p);
        delete m;
    });
    m_list->installEventFilter(this);
    m_address->installEventFilter(this);
}

void MainWindow::buildMenus()
{
    QMenuBar *mb = menuBar();
    QMenu *file = mb->addMenu(tr("&File"));
    file->addAction(aNew);
    file->addAction(aOpen);
    m_recentMenu = file->addMenu(tr("Recent archives"));
    connect(m_recentMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildRecentMenu);
    file->addSeparator();
    file->addAction(aNewFolder);
    file->addSeparator();
    file->addAction(aExit);

    QMenu *edit = mb->addMenu(tr("&Edit"));
    edit->addAction(aCut);
    edit->addAction(aCopy);
    edit->addAction(aPaste);
    edit->addAction(aDelete);
    edit->addAction(aRename);
    edit->addSeparator();
    edit->addAction(aExtract);
    edit->addAction(aTest);
    edit->addSeparator();
    edit->addAction(aSelectAll);
    edit->addAction(aPassword);

    QMenu *view = mb->addMenu(tr("&View"));
    view->addAction(aTree);
    view->addAction(aHidden);
    QMenu *theme = view->addMenu(tr("Theme"));
    theme->addAction(aThemeSystem);
    theme->addAction(aThemeLight);
    theme->addAction(aThemeDark);
    view->addSeparator();
    view->addAction(aColumns);
    view->addAction(aInfo);
    view->addAction(aProps);
    view->addSeparator();
    view->addAction(aRefresh);

    QMenu *tools = mb->addMenu(tr("&Tools"));
    tools->addAction(aOptions);

    QMenu *help = mb->addMenu(tr("&Help"));
    help->addAction(aHome);
    help->addSeparator();
    help->addAction(aAbout);
    m_menus[0] = file;
    m_menus[1] = edit;
    m_menus[2] = view;
    m_menus[3] = tools;
    m_menus[4] = help;
}

QMenu *MainWindow::menu(int index) const { return m_menus[index]; }

void MainWindow::refreshIcons()
{
    Theme &t = Theme::instance();
    aNew->setIcon(t.icon(QStringLiteral("new-archive")));
    aOpen->setIcon(t.icon(QStringLiteral("open-archive")));
    aCut->setIcon(t.icon(QStringLiteral("cut")));
    aCopy->setIcon(t.icon(QStringLiteral("copy")));
    aPaste->setIcon(t.icon(QStringLiteral("paste")));
    aDelete->setIcon(t.icon(QStringLiteral("delete")));
    aExtract->setIcon(t.icon(QStringLiteral("extract")));
    aTest->setIcon(t.icon(QStringLiteral("test")));
    aInfo->setIcon(t.icon(QStringLiteral("info")));
    aProps->setIcon(t.icon(QStringLiteral("properties")));
    aColumns->setIcon(t.icon(QStringLiteral("columns")));
    aOptions->setIcon(t.icon(QStringLiteral("settings")));
    aRefresh->setIcon(t.icon(QStringLiteral("refresh")));
    aNewFolder->setIcon(t.icon(QStringLiteral("folder-new")));
    aRename->setIcon(t.icon(QStringLiteral("rename")));
    aBack->setIcon(t.icon(QStringLiteral("back")));
    aForward->setIcon(t.icon(QStringLiteral("forward")));
    aUp->setIcon(t.icon(QStringLiteral("up")));
    aGo->setIcon(t.icon(QStringLiteral("go")));
    aPassword->setIcon(t.icon(QStringLiteral("key")));
    aAbout->setIcon(t.icon(QStringLiteral("help")));
    aHome->setIcon(t.icon(QStringLiteral("link")));
    aExit->setIcon(t.icon(QStringLiteral("close")));
    if (m_list && !m_list->allRows().isEmpty())
        refresh();
}

void MainWindow::applySettings()
{
    QSettings &st = Util::settings();
    bool hidden = st.value(QStringLiteral("FileManager/showHidden"), false).toBool();
    bool archTree = st.value(QStringLiteral("FileManager/archivesInTree"), false).toBool();
    QDir::Filters f = QDir::AllDirs | QDir::NoDotAndDotDot;
    if (hidden)
        f |= QDir::Hidden;
    if (archTree) {
        f |= QDir::Files;
        m_fsModel->setNameFilters({QStringLiteral("*.kgb")});
        m_fsModel->setNameFilterDisables(false);
    } else {
        m_fsModel->setNameFilters(QStringList());
    }
    m_fsModel->setFilter(f);
    {
        QSignalBlocker b(aHidden);
        aHidden->setChecked(hidden);
    }
    bool tree = st.value(QStringLiteral("View/showTree"), true).toBool();
    {
        QSignalBlocker b(aTree);
        aTree->setChecked(tree);
    }
    m_tree->setVisible(tree);
    Theme::Mode tm = Theme::modeFromString(st.value(QStringLiteral("General/theme"), QStringLiteral("system")).toString());
    aThemeSystem->setChecked(tm == Theme::System);
    aThemeLight->setChecked(tm == Theme::Light);
    aThemeDark->setChecked(tm == Theme::Dark);
    QList<bool> cols;
    for (int i = 0; i < FileList::ColCount; i++)
        cols << st.value(QStringLiteral("Columns/%1").arg(i), i == FileList::ColCreated || i == FileList::ColAccessed ? false : true).toBool();
    m_list->setColumnsVisible(cols);
    if (st.value(QStringLiteral("General/saveLayout"), true).toBool()) {
        QByteArray geo = st.value(QStringLiteral("MainWindow/geometry")).toByteArray();
        if (!geo.isEmpty() && !m_list->property("layoutRestored").toBool()) {
            restoreGeometry(geo);
            m_split->restoreState(st.value(QStringLiteral("MainWindow/splitter")).toByteArray());
            m_list->setProperty("layoutRestored", true);
        }
    }
}

void MainWindow::saveLayout()
{
    QSettings &st = Util::settings();
    if (st.value(QStringLiteral("General/saveLayout"), true).toBool()) {
        st.setValue(QStringLiteral("MainWindow/geometry"), saveGeometry());
        st.setValue(QStringLiteral("MainWindow/splitter"), m_split->saveState());
    }
    QList<bool> cols = m_list->columnsVisible();
    for (int i = 0; i < cols.size(); i++)
        st.setValue(QStringLiteral("Columns/%1").arg(i), cols[i]);
    st.sync();
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    saveLayout();
    QMainWindow::closeEvent(e);
}

//---------------------------------------------------------------------------------------------------------------
// navigation
//---------------------------------------------------------------------------------------------------------------

void MainWindow::setStatus(const QString &text) { m_statusLeft->setText(text); }

void MainWindow::openPath(const QString &path)
{
    QFileInfo fi(path);
    if (fi.isDir())
        showDirectory(fi.absoluteFilePath());
    else if (fi.isFile()) {
        if (Util::isKgbName(fi.fileName()))
            openArchive(fi.absoluteFilePath());
        else
            showDirectory(fi.absolutePath());
    } else
        showDirectory(QDir::homePath());
}

void MainWindow::showDirectory(const QString &dir, bool addToHistory)
{
    Location l;
    l.path = QDir::cleanPath(QFileInfo(dir).absoluteFilePath());
    navigate(l, addToHistory);
}

bool MainWindow::openArchive(const QString &path, const QString &password)
{
    Ops::OpenedArchive a;
    Ops::OpenResult r = Ops::open(this, path, a, password);
    if (r == Ops::Failed)
        return false;
    // a "locked" archive (no password given) is still shown, with a note
    m_arch = a;
    Location l;
    l.archive = true;
    l.path = a.path;
    navigate(l, true);
    return true;
}

void MainWindow::navigate(const Location &loc, bool addToHistory)
{
    if (addToHistory && !(m_current.path.isEmpty())) {
        if (m_current.archive != loc.archive || m_current.path != loc.path || m_current.inner != loc.inner) {
            m_back.push_back(m_current);
            m_forward.clear();
        }
    }
    m_current = loc;
    m_inArchive = loc.archive;
    m_inner = loc.inner;
    if (m_inArchive) {
        listArchive();
    } else {
        m_dir = loc.path;
        Util::settings().setValue(QStringLiteral("FileManager/lastDirectory"), m_dir);
        listDirectory();
        syncTree();
    }
    updateAddress();
    updateTitle();
    updateActions();
    updateStatus();
}

void MainWindow::goBack()
{
    if (m_back.isEmpty())
        return;
    Location l = m_back.takeLast();
    m_forward.push_back(m_current);
    if (l.archive && m_arch.path != l.path) {
        Ops::OpenedArchive a;
        if (Ops::open(this, l.path, a) == Ops::Failed)
            return;
        m_arch = a;
    }
    navigate(l, false);
}

void MainWindow::goForward()
{
    if (m_forward.isEmpty())
        return;
    Location l = m_forward.takeLast();
    m_back.push_back(m_current);
    if (l.archive && m_arch.path != l.path) {
        Ops::OpenedArchive a;
        if (Ops::open(this, l.path, a) == Ops::Failed)
            return;
        m_arch = a;
    }
    navigate(l, false);
}

void MainWindow::goUp()
{
    if (m_inArchive) {
        Location l = m_current;
        if (!l.inner.isEmpty()) {
            int i = l.inner.lastIndexOf(QLatin1Char('/'));
            l.inner = i < 0 ? QString() : l.inner.left(i);
            navigate(l, true);
        } else {
            // leave the archive: back to its directory
            Location d;
            d.path = QFileInfo(m_arch.path).absolutePath();
            navigate(d, true);
        }
        return;
    }
    QDir d(m_dir);
    if (d.cdUp())
        showDirectory(d.absolutePath());
}

void MainWindow::goToText(const QString &textIn)
{
    QString text = textIn.trimmed();
    if (text.startsWith(QStringLiteral("~")))
        text = QDir::homePath() + text.mid(1);
    QFileInfo fi(text);
    if (fi.isDir()) {
        showDirectory(fi.absoluteFilePath());
        return;
    }
    if (fi.isFile()) {
        if (Util::isKgbName(fi.fileName()))
            openArchive(fi.absoluteFilePath());
        else
            showDirectory(fi.absolutePath());
        return;
    }
    // a path inside an archive: /dir/archive.kgb/inner/dir
    int i = text.indexOf(QStringLiteral(".kgb/"), 0, Qt::CaseInsensitive);
    if (i > 0) {
        QString arch = text.left(i + 4);
        QString inner = text.mid(i + 5);
        while (inner.endsWith(QLatin1Char('/')))
            inner.chop(1);
        if (QFileInfo(arch).isFile()) {
            if (m_inArchive && m_arch.path == QFileInfo(arch).absoluteFilePath()) {
                Location l = m_current;
                l.inner = inner;
                navigate(l, true);
            } else if (openArchive(arch)) {
                Location l = m_current;
                l.inner = inner;
                navigate(l, false);
            }
            return;
        }
    }
    setStatus(tr("Cannot find the path %1").arg(text));
    updateAddress();
}

void MainWindow::onAddressEntered() { goToText(m_address->currentText()); }

void MainWindow::onTreeClicked(const QModelIndex &idx)
{
    QString p = m_fsModel->filePath(idx);
    QFileInfo fi(p);
    if (fi.isDir())
        showDirectory(p);
    else if (Util::isKgbName(fi.fileName()))
        openArchive(p);
}

void MainWindow::syncTree()
{
    QModelIndex ix = m_fsModel->index(m_dir);
    if (!ix.isValid())
        return;
    for (QModelIndex p = ix.parent(); p.isValid(); p = p.parent())
        m_tree->expand(p);
    m_tree->setCurrentIndex(ix);
    m_tree->scrollTo(ix, QAbstractItemView::PositionAtCenter);
}

void MainWindow::updateAddress()
{
    QString text;
    if (m_inArchive)
        text = m_arch.path + QLatin1Char('/') + (m_inner.isEmpty() ? QString() : m_inner + QLatin1Char('/'));
    else
        text = m_dir.endsWith(QLatin1Char('/')) ? m_dir : m_dir + QLatin1Char('/');
    QSignalBlocker b(m_address);
    int idx = m_address->findText(text);
    if (idx >= 0)
        m_address->removeItem(idx);
    m_address->insertItem(0, text);
    m_address->setCurrentIndex(0);
}

void MainWindow::updateTitle()
{
    if (m_inArchive)
        setWindowTitle(QFileInfo(m_arch.path).fileName() + QStringLiteral(" - KGB Archiver"));
    else
        setWindowTitle(QStringLiteral("KGB Archiver"));
}

void MainWindow::refresh()
{
    if (m_inArchive)
        listArchive();
    else
        listDirectory();
    updateActions();
    updateStatus();
}

//---------------------------------------------------------------------------------------------------------------
// listing
//---------------------------------------------------------------------------------------------------------------

FileRow MainWindow::makeRow(const QFileInfo &fi) const
{
    static QMimeDatabase db;
    FileRow r;
    r.name = fi.fileName();
    r.path = fi.absoluteFilePath();
    r.isDir = fi.isDir();
    r.isArchive = !r.isDir && Util::isArchiveName(r.name);
    r.size = r.isDir ? 0 : (quint64)fi.size();
    r.created = fi.birthTime();
    r.modified = fi.lastModified();
    r.accessed = fi.lastRead();
    r.type = Util::typeDescription(fi);
    r.attrs = Util::attributesUnix(fi);
    QMimeType mt = r.isDir ? QMimeType() : db.mimeTypeForFile(fi, QMimeDatabase::MatchExtension);
    r.icon = r.isDir ? Theme::instance().folderIcon() : (Util::isKgbName(r.name) ? Theme::instance().icon(QStringLiteral("mt-kgb")) : Theme::instance().fileIcon(mt, false, r.isArchive));
    return r;
}

void MainWindow::listDirectory()
{
    setCursor(Qt::WaitCursor);
    QSettings &st = Util::settings();
    QDir::Filters f = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System;
    if (st.value(QStringLiteral("FileManager/showHidden"), false).toBool())
        f |= QDir::Hidden;
    QDir d(m_dir);
    QVector<FileRow> rows;
    if (m_dir != QLatin1String("/")) {
        FileRow up;
        up.name = QStringLiteral("..");
        up.path = QFileInfo(m_dir).absolutePath();
        up.isDir = true;
        up.isUp = true;
        up.type = tr("Directory");
        up.icon = Theme::instance().folderIcon(true);
        up.attrs = Util::attributesUnix(QFileInfo(up.path));
        rows.push_back(up);
    }
    if (!d.isReadable()) {
        FileRow note;
        note.name = tr("Access denied");
        note.isNote = true;
        rows.push_back(note);
    } else {
        const QFileInfoList list = d.entryInfoList(f, QDir::Unsorted);
        rows.reserve(list.size() + 1);
        for (const QFileInfo &fi : list)
            rows.push_back(makeRow(fi));
    }
    m_groupTitles = {tr("Directories"), tr("Archives"), tr("Files")};
    m_list->setRows(rows, st.value(QStringLiteral("FileManager/groups"), true).toBool(), m_groupTitles);
    unsetCursor();
}

void MainWindow::listArchive()
{
    QSettings &st = Util::settings();
    static QMimeDatabase db;
    QVector<FileRow> rows;
    FileRow up;
    up.name = QStringLiteral("..");
    up.isDir = true;
    up.isUp = true;
    up.type = tr("Directory");
    up.icon = Theme::instance().folderIcon(true);
    rows.push_back(up);
    if (!m_arch.info.listAvailable) {
        FileRow note;
        note.name = tr("(the file list is encrypted - extract the archive to see it)");
        note.isNote = true;
        rows.push_back(note);
    } else {
        QString prefix = m_inner.isEmpty() ? QString() : m_inner + QLatin1Char('/');
        std::set<QString> dirsSeen;
        QMap<QString, kgbeng::Entry> dirEntries;
        QVector<FileRow> dirs, files;
        for (const kgbeng::Entry &e : m_arch.info.entries) {
            QString p = QString::fromStdString(e.path);
            if (!p.startsWith(prefix))
                continue;
            QString rest = p.mid(prefix.size());
            if (rest.isEmpty())
                continue;
            int slash = rest.indexOf(QLatin1Char('/'));
            if (slash >= 0) {
                QString dn = rest.left(slash);
                if (!dirsSeen.count(dn)) {
                    dirsSeen.insert(dn);
                    FileRow r;
                    r.name = dn;
                    r.path = prefix + dn;
                    r.isDir = true;
                    r.type = tr("Directory");
                    r.icon = Theme::instance().folderIcon();
                    r.attrs = Util::attributesWindows(kgbeng::AttrDirectory, true);
                    dirs.push_back(r);
                }
                continue;
            }
            if (e.isDir) {
                if (!dirsSeen.count(rest)) {
                    dirsSeen.insert(rest);
                    FileRow r;
                    r.name = rest;
                    r.path = p;
                    r.isDir = true;
                    r.type = tr("Directory");
                    r.icon = Theme::instance().folderIcon();
                    r.attrs = Util::attributesWindows(e.attrib, true);
                    if (e.mtime) r.modified = QDateTime::fromSecsSinceEpoch(e.mtime);
                    if (e.ctime) r.created = QDateTime::fromSecsSinceEpoch(e.ctime);
                    if (e.atime) r.accessed = QDateTime::fromSecsSinceEpoch(e.atime);
                    dirs.push_back(r);
                }
                continue;
            }
            FileRow r;
            r.name = rest;
            r.path = p;
            r.size = e.size;
            if (e.mtime) r.modified = QDateTime::fromSecsSinceEpoch(e.mtime);
            if (e.ctime) r.created = QDateTime::fromSecsSinceEpoch(e.ctime);
            if (e.atime) r.accessed = QDateTime::fromSecsSinceEpoch(e.atime);
            QFileInfo fi(rest);
            r.isArchive = Util::isArchiveName(rest);
            r.type = Util::typeDescription(fi);
            r.attrs = Util::attributesWindows(e.attrib, false);
            QMimeType mt = db.mimeTypeForFile(rest, QMimeDatabase::MatchExtension);
            r.icon = Util::isKgbName(rest) ? Theme::instance().icon(QStringLiteral("mt-kgb")) : Theme::instance().fileIcon(mt, false, r.isArchive);
            files.push_back(r);
        }
        rows += dirs;
        rows += files;
    }
    m_groupTitles = {tr("Directories"), tr("Archives"), tr("Files")};
    m_list->setRows(rows, st.value(QStringLiteral("FileManager/groups"), true).toBool(), m_groupTitles);
}

//---------------------------------------------------------------------------------------------------------------
// state of the actions
//---------------------------------------------------------------------------------------------------------------

QStringList MainWindow::selectedPaths() const
{
    QStringList l;
    for (const FileRow &r : m_list->selectedRows())
        if (!m_inArchive)
            l << r.path;
    return l;
}

QStringList MainWindow::selectedArchivePaths() const
{
    QStringList l;
    for (const FileRow &r : m_list->selectedRows())
        if (m_inArchive)
            l << r.path;
    return l;
}

bool MainWindow::clipboardHasFiles() const
{
    const QMimeData *m = QApplication::clipboard()->mimeData();
    return m && m->hasUrls();
}

void MainWindow::updateActions()
{
    QVector<FileRow> sel = m_list->selectedRows();
    bool any = !sel.isEmpty();
    bool dir = !m_inArchive;
    bool selArchive = dir && sel.size() == 1 && Util::isKgbName(sel[0].name) && !sel[0].isDir;
    aCut->setEnabled(dir && any);
    aCopy->setEnabled(dir && any);
    aPaste->setEnabled(dir && clipboardHasFiles());
    aDelete->setEnabled(dir && any);
    aRename->setEnabled(dir && sel.size() == 1);
    aNewFolder->setEnabled(dir);
    aExtract->setEnabled(m_inArchive || selArchive);
    aTest->setEnabled(m_inArchive || selArchive);
    aInfo->setEnabled(m_inArchive || selArchive);
    aProps->setEnabled(sel.size() == 1);
    aPassword->setEnabled(m_inArchive && m_arch.info.encrypted && !m_arch.info.listAvailable);
    aBack->setEnabled(!m_back.isEmpty());
    aForward->setEnabled(!m_forward.isEmpty());
    aUp->setEnabled(m_inArchive || m_dir != QLatin1String("/"));
    aSelectAll->setEnabled(true);
}

void MainWindow::onSelectionChanged()
{
    updateActions();
    updateStatus();
}

void MainWindow::updateStatus()
{
    QVector<FileRow> all = m_list->allRows();
    int n = 0;
    for (const FileRow &r : all)
        if (!r.isUp && !r.isNote)
            n++;
    QVector<FileRow> sel = m_list->selectedRows();
    QString left;
    if (!sel.isEmpty()) {
        quint64 bytes = 0;
        for (const FileRow &r : sel)
            if (!r.isDir)
                bytes += r.size;
        left = tr("Selected: %1 (%2)").arg(sel.size()).arg(Util::formatSize(bytes));
    } else {
        left = tr("Ready");
    }
    setStatus(left);
    if (m_inArchive) {
        const kgbeng::ArchiveInfo &i = m_arch.info;
        QString fmt = i.version == 3 ? QStringLiteral("KGB3") : (i.version == 2 ? QStringLiteral("KGB2") : QStringLiteral("KGB1"));
        QString s = fmt + QStringLiteral(" | ") + Util::algorithmShortName(i.algorithm);
        if (i.encrypted)
            s += QStringLiteral(" | ") + (i.version == 3 ? tr("AES-256-GCM") : tr("encrypted"));
        m_statusRight->setText(s + QStringLiteral(" | ") + tr("Items: %1").arg(n));
    } else {
        m_statusRight->setText(tr("Items: %1").arg(n));
    }
}

void MainWindow::retranslateStatus() { updateStatus(); }

//---------------------------------------------------------------------------------------------------------------
// actions
//---------------------------------------------------------------------------------------------------------------

kgbeng::Entry MainWindow::entryFor(const QString &path) const
{
    for (const kgbeng::Entry &e : m_arch.info.entries)
        if (QString::fromStdString(e.path) == path)
            return e;
    kgbeng::Entry e;
    e.path = path.toStdString();
    e.isDir = true;
    e.attrib = kgbeng::AttrDirectory;
    return e;
}

void MainWindow::onRowActivated(const FileRow &row)
{
    if (row.isNote) {
        if (m_inArchive && !m_arch.info.listAvailable)
            enterPassword();
        return;
    }
    if (m_inArchive) {
        if (row.isUp) {
            goUp();
        } else if (row.isDir) {
            Location l = m_current;
            l.inner = row.path;
            navigate(l, true);
        } else {
            // extract the entry: the dialog preselects it
            QStringList sel{row.path};
            ExtractDialog dlg(m_arch.path, m_arch.info, m_arch.password, sel, this);
            if (dlg.exec() == QDialog::Accepted)
                Ops::extract(this, m_arch, dlg.options());
        }
        return;
    }
    if (row.isUp) {
        showDirectory(row.path);
    } else if (row.isDir) {
        showDirectory(row.path);
    } else if (Util::isKgbName(row.name)) {
        openArchive(row.path);
    } else {
        QDesktopServices::openUrl(QUrl::fromLocalFile(row.path));
    }
}

void MainWindow::openArchiveDialog()
{
    QString start = m_inArchive ? QFileInfo(m_arch.path).absolutePath() : m_dir;
    QString f = QFileDialog::getOpenFileName(this, tr("Open archive"), start, tr("KGB archives (*.kgb);;All files (*)"));
    if (!f.isEmpty())
        openArchive(f);
}

void MainWindow::newArchive(const QStringList &filesIn)
{
    QStringList files = filesIn;
    if (files.isEmpty() && !m_inArchive)
        files = selectedPaths();
    QString suggested = NewArchiveDialog::suggestedArchive(files);
    if (files.isEmpty() && !m_inArchive)
        suggested = QDir(m_dir).filePath(QFileInfo(m_dir).fileName().isEmpty() ? QStringLiteral("archive.kgb") : QFileInfo(m_dir).fileName() + QStringLiteral(".kgb"));
    if (files.size() > 1 || (files.isEmpty() && !m_inArchive))
        suggested = QDir(files.isEmpty() ? m_dir : QFileInfo(files.first()).absolutePath()).filePath((files.isEmpty() ? QFileInfo(m_dir) : QFileInfo(QFileInfo(files.first()).absolutePath())).fileName() + QStringLiteral(".kgb"));
    NewArchiveDialog dlg(files, suggested, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    int rc = Ops::create(this, dlg.spec(), false, dlg.showAfter());
    if (rc == 0 && !m_inArchive)
        refresh();
}

void MainWindow::extractSelection()
{
    Ops::OpenedArchive a;
    QStringList pre;
    if (m_inArchive) {
        a = m_arch;
        if (!a.info.listAvailable) {
            enterPassword();
            if (!m_arch.info.listAvailable)
                return;
            a = m_arch;
        }
        pre = selectedArchivePaths();
    } else {
        QVector<FileRow> sel = m_list->selectedRows();
        if (sel.size() != 1 || !Util::isKgbName(sel[0].name))
            return;
        if (Ops::open(this, sel[0].path, a) != Ops::Opened)
            return;
    }
    ExtractDialog dlg(a.path, a.info, a.password, pre, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    ExtractOptions o = dlg.options();
    int rc = Ops::extract(this, a, o);
    if (rc == 0 && !m_inArchive)
        refresh();
}

void MainWindow::testArchive()
{
    Ops::OpenedArchive a;
    if (m_inArchive) {
        a = m_arch;
    } else {
        QVector<FileRow> sel = m_list->selectedRows();
        if (sel.size() != 1 || !Util::isKgbName(sel[0].name))
            return;
        if (Ops::open(this, sel[0].path, a) != Ops::Opened)
            return;
    }
    Ops::test(this, a);
}

void MainWindow::showInformation()
{
    if (m_inArchive) {
        InformationDialog(m_arch.path, m_arch.info, this).exec();
        return;
    }
    QVector<FileRow> sel = m_list->selectedRows();
    if (sel.size() != 1 || !Util::isKgbName(sel[0].name))
        return;
    Ops::OpenedArchive a;
    Ops::OpenResult r = Ops::open(this, sel[0].path, a);
    if (r != Ops::Failed)
        InformationDialog(a.path, a.info, this).exec();
}

void MainWindow::showProperties()
{
    QVector<FileRow> sel = m_list->selectedRows();
    if (sel.size() != 1)
        return;
    if (m_inArchive) {
        PropertiesDialog(entryFor(sel[0].path), this).exec();
        return;
    }
    PropertiesDialog dlg(QFileInfo(sel[0].path), this);
    if (dlg.exec() == QDialog::Accepted)
        refresh();
}

void MainWindow::showOptions()
{
    OptionsDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        QSettings &st = Util::settings();
        Theme::instance().setMode(Theme::modeFromString(st.value(QStringLiteral("General/theme")).toString()));
        applySettings();
        refresh();
    }
}

void MainWindow::selectColumns()
{
    ColumnsDialog dlg(m_list->columnsVisible(), this);
    if (dlg.exec() == QDialog::Accepted) {
        m_list->setColumnsVisible(dlg.visible());
        QSettings &st = Util::settings();
        QList<bool> v = dlg.visible();
        for (int i = 0; i < v.size(); i++)
            st.setValue(QStringLiteral("Columns/%1").arg(i), v[i]);
    }
}

void MainWindow::showAbout() { AboutDialog(this).exec(); }

void MainWindow::enterPassword()
{
    if (!m_inArchive)
        return;
    Ops::OpenedArchive a;
    Ops::OpenResult r = Ops::open(this, m_arch.path, a);
    if (r == Ops::Opened) {
        m_arch = a;
        m_current.inner.clear();
        navigate(m_current, false);
    }
}

void MainWindow::setThemeMode(int mode)
{
    Util::settings().setValue(QStringLiteral("General/theme"), Theme::modeToString((Theme::Mode)mode));
    Theme::instance().setMode((Theme::Mode)mode);
}

void MainWindow::rebuildRecentMenu()
{
    m_recentMenu->clear();
    const QStringList l = Ops::recentArchives();
    for (const QString &p : l) {
        QAction *a = m_recentMenu->addAction(QFileInfo(p).fileName() + QStringLiteral("  -  ") + QFileInfo(p).absolutePath());
        connect(a, &QAction::triggered, this, [this, p]() { openArchive(p); });
    }
    if (l.isEmpty())
        m_recentMenu->addAction(tr("(empty)"))->setEnabled(false);
    else {
        m_recentMenu->addSeparator();
        QAction *c = m_recentMenu->addAction(tr("Clear the list"));
        connect(c, &QAction::triggered, this, []() { Util::settings().setValue(QStringLiteral("recentArchives"), QStringList()); });
    }
}

QMenu *MainWindow::createContextMenu()
{
    QMenu *m = new QMenu(this);
    QVector<FileRow> sel = m_list->selectedRows();
    if (m_inArchive) {
        m->addAction(aExtract);
        m->addAction(aTest);
        m->addAction(aInfo);
        m->addSeparator();
        m->addAction(aSelectAll);
        m->addAction(aProps);
        return m;
    }
    if (sel.size() == 1 && !sel[0].isDir) {
        QAction *open = m->addAction(tr("Open"));
        connect(open, &QAction::triggered, this, [this, r = sel[0]]() { onRowActivated(r); });
    } else if (sel.size() == 1 && sel[0].isDir) {
        QAction *open = m->addAction(tr("Open"));
        connect(open, &QAction::triggered, this, [this, r = sel[0]]() { onRowActivated(r); });
    }
    if (!sel.isEmpty()) {
        QAction *c = m->addAction(Theme::instance().icon(QStringLiteral("new-archive")), tr("Compress to an archive..."));
        connect(c, &QAction::triggered, this, [this]() { newArchive(); });
    }
    if (sel.size() == 1 && Util::isKgbName(sel[0].name)) {
        m->addAction(aExtract);
        m->addAction(aTest);
        m->addAction(aInfo);
    }
    m->addSeparator();
    m->addAction(aCut);
    m->addAction(aCopy);
    m->addAction(aPaste);
    m->addAction(aRename);
    m->addAction(aDelete);
    m->addSeparator();
    m->addAction(aNewFolder);
    m->addAction(aProps);
    return m;
}

//---------------------------------------------------------------------------------------------------------------
// file operations
//---------------------------------------------------------------------------------------------------------------

void MainWindow::copyToClipboard(bool cut)
{
    QStringList paths = selectedPaths();
    if (paths.isEmpty())
        return;
    QList<QUrl> urls;
    QByteArray gnome = cut ? "cut" : "copy";
    for (const QString &p : paths) {
        urls << QUrl::fromLocalFile(p);
        gnome += "\n" + QUrl::fromLocalFile(p).toEncoded();
    }
    QMimeData *m = new QMimeData;
    m->setUrls(urls);
    m->setData(QStringLiteral("x-special/gnome-copied-files"), gnome);
    m->setData(QStringLiteral("application/x-kde-cutselection"), cut ? "1" : "0");
    QApplication::clipboard()->setMimeData(m);
    m_cutClipboard = cut;
    updateActions();
}

void MainWindow::cutSelection() { copyToClipboard(true); }
void MainWindow::copySelection() { copyToClipboard(false); }

void MainWindow::pasteClipboard()
{
    const QMimeData *m = QApplication::clipboard()->mimeData();
    if (!m || !m->hasUrls() || m_inArchive)
        return;
    bool cut = m->data(QStringLiteral("application/x-kde-cutselection")) == "1" || m->data(QStringLiteral("x-special/gnome-copied-files")).startsWith("cut");
    setCursor(Qt::WaitCursor);
    int failed = 0;
    for (const QUrl &u : m->urls()) {
        if (!u.isLocalFile())
            continue;
        QString src = u.toLocalFile();
        QFileInfo si(src);
        if (!si.exists() && !si.isSymLink())
            continue;
        if (si.isDir() && (m_dir + QLatin1Char('/')).startsWith(si.absoluteFilePath() + QLatin1Char('/'))) {
            failed++;	// into itself
            continue;
        }
        if (cut) {
            if (si.absolutePath() == m_dir)
                continue;
            QString dst = m_dir + QLatin1Char('/') + Util::uniqueName(m_dir, si.fileName());
            if (QFile::rename(src, dst))
                continue;
            QString np;
            if (copyRecursive(src, m_dir, &np)) {
                if (si.isDir() && !si.isSymLink())
                    QDir(src).removeRecursively();
                else
                    QFile::remove(src);
            } else
                failed++;
        } else {
            if (!copyRecursive(src, m_dir, nullptr))
                failed++;
        }
    }
    unsetCursor();
    if (cut)
        QApplication::clipboard()->clear();
    if (failed)
        QMessageBox::warning(this, QStringLiteral("KGB Archiver"), tr("Some files could not be copied or moved."));
    refresh();
}

void MainWindow::deleteSelection()
{
    QStringList paths = selectedPaths();
    if (paths.isEmpty())
        return;
    if (Util::settings().value(QStringLiteral("FileManager/confirmDelete"), true).toBool()) {
        if (QMessageBox::question(this, QStringLiteral("KGB Archiver"), tr("Are you sure you want to move the selected files and directories to the trash?"),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
    }
    for (const QString &p : paths) {
        if (QFile::moveToTrash(p))
            continue;
        if (QMessageBox::question(this, QStringLiteral("KGB Archiver"), tr("Cannot move %1 to the trash. Delete it permanently?").arg(QFileInfo(p).fileName()),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
            QFileInfo fi(p);
            if (fi.isDir() && !fi.isSymLink())
                QDir(p).removeRecursively();
            else
                QFile::remove(p);
        }
    }
    refresh();
}

void MainWindow::renameSelection()
{
    QStringList paths = selectedPaths();
    if (paths.size() != 1)
        return;
    QFileInfo fi(paths[0]);
    bool ok = false;
    QString n = QInputDialog::getText(this, tr("Rename"), tr("New name:"), QLineEdit::Normal, fi.fileName(), &ok);
    if (!ok || n.isEmpty() || n == fi.fileName())
        return;
    if (n.contains(QLatin1Char('/')) || QFileInfo::exists(fi.absolutePath() + QLatin1Char('/') + n)) {
        QMessageBox::warning(this, QStringLiteral("KGB Archiver"), tr("The name is not valid or already exists."));
        return;
    }
    if (!QFile::rename(paths[0], fi.absolutePath() + QLatin1Char('/') + n))
        QMessageBox::warning(this, QStringLiteral("KGB Archiver"), tr("Cannot rename the file."));
    refresh();
}

void MainWindow::newFolder()
{
    if (m_inArchive)
        return;
    bool ok = false;
    QString n = QInputDialog::getText(this, tr("New folder"), tr("Name:"), QLineEdit::Normal, Util::uniqueName(m_dir, tr("New folder")), &ok);
    if (!ok || n.isEmpty())
        return;
    if (!QDir(m_dir).mkdir(n))
        QMessageBox::warning(this, QStringLiteral("KGB Archiver"), tr("Cannot create the directory."));
    refresh();
}

//---------------------------------------------------------------------------------------------------------------
// drag and drop, keys
//---------------------------------------------------------------------------------------------------------------

void MainWindow::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls())
        e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *e)
{
    QStringList paths;
    for (const QUrl &u : e->mimeData()->urls())
        if (u.isLocalFile())
            paths << u.toLocalFile();
    if (paths.isEmpty())
        return;
    e->acceptProposedAction();
    onFilesDropped(paths, QString());
}

void MainWindow::onFilesDropped(const QStringList &paths, const QString &)
{
    // one archive: open it; anything else: the "New archive" window with the files
    if (paths.size() == 1 && QFileInfo(paths[0]).isFile() && Util::isKgbName(paths[0])) {
        openArchive(paths[0]);
        return;
    }
    newArchive(paths);
}

bool MainWindow::eventFilter(QObject *obj, QEvent *e)
{
    if (obj == m_list && e->type() == QEvent::KeyPress) {
        QKeyEvent *k = static_cast<QKeyEvent *>(e);
        if (k->key() == Qt::Key_Backspace) {
            goUp();
            return true;
        }
        if ((k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) && !(k->modifiers() & Qt::AltModifier)) {
            QTreeWidgetItem *it = m_list->currentItem();
            FileRow r = m_list->rowOf(it);
            if (!r.name.isEmpty()) {
                onRowActivated(r);
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(obj, e);
}
