#include "newarchivedialog.h"
#include "theme.h"
#include "uihelpers.h"
#include "util.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

NewArchiveDialog::NewArchiveDialog(const QStringList &files, const QString &archivePath, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("New archive"));
    setMinimumWidth(600);
    QSettings &st = Util::settings();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 10, 14, 12);
    root->setSpacing(8);
    m_tabs = new QTabWidget;
    root->addWidget(m_tabs, 1);

    // ---- general ----
    QWidget *general = new QWidget;
    auto *gl = new QVBoxLayout(general);
    gl->setContentsMargins(0, 10, 0, 0);
    gl->setSpacing(8);

    auto *nameRow = new QHBoxLayout;
    m_archive = new QLineEdit;
    nameRow->addWidget(m_archive, 1);
    QPushButton *browse = new QPushButton(QStringLiteral("..."));
    browse->setMinimumWidth(0);
    browse->setFixedWidth(36);
    browse->setToolTip(tr("Choose the archive file"));
    nameRow->addWidget(browse);
    QPushButton *recent = new QPushButton(QStringLiteral("»"));
    recent->setMinimumWidth(0);
    recent->setFixedWidth(30);
    recent->setToolTip(tr("Recent archives"));
    nameRow->addWidget(recent);
    gl->addWidget(UiH::card(tr("Archive name"), nameRow));

    auto *cols = new QHBoxLayout;
    cols->setSpacing(8);
    auto *left = new QVBoxLayout;
    left->setSpacing(8);
    auto *right = new QVBoxLayout;
    right->setSpacing(8);

    auto *fmt = new QHBoxLayout;
    m_kgb = new QRadioButton(QStringLiteral("KGB"));
    m_kgb->setChecked(true);
    m_zip = new QRadioButton(QStringLiteral("ZIP"));
    m_zip->setEnabled(false);
    m_zip->setToolTip(tr("Windows only"));
    fmt->addWidget(m_kgb);
    fmt->addWidget(m_zip);
    fmt->addStretch(1);
    left->addWidget(UiH::card(tr("Archive format"), fmt));

    m_algorithm = new QComboBox;
    for (int a = 0; a < 10; a++)
        m_algorithm->addItem(Util::algorithmName(a));
    auto *al = new QVBoxLayout;
    al->addWidget(m_algorithm);
    left->addWidget(UiH::card(tr("Compression algorithm"), al));

    m_level = new QComboBox;
    for (int l = 0; l < 10; l++)
        m_level->addItem(Util::levelName(l));
    auto *ll = new QVBoxLayout;
    ll->addWidget(m_level);
    left->addWidget(UiH::card(tr("Compression level"), ll));
    left->addStretch(1);

    auto *pw = new QVBoxLayout;
    pw->setSpacing(6);
    m_password = new QLineEdit;
    m_password->setEchoMode(QLineEdit::Password);
    m_confirm = new QLineEdit;
    m_confirm->setEchoMode(QLineEdit::Password);
    m_confirm->setPlaceholderText(tr("Repeat the password"));
    m_show = new QCheckBox(tr("Show"));
    auto *pwRow = new QHBoxLayout;
    pwRow->addWidget(m_password, 1);
    pwRow->addWidget(m_show);
    pw->addLayout(pwRow);
    pw->addWidget(m_confirm);
    m_pwNote = new QLabel;
    m_pwNote->setObjectName(QStringLiteral("warn"));
    m_pwNote->setWordWrap(true);
    m_pwNote->setVisible(false);
    pw->addWidget(m_pwNote);
    right->addWidget(UiH::card(tr("Password"), pw));

    auto *sfx = new QVBoxLayout;
    m_sfx = new QCheckBox(tr("Create a self-extracting archive"));
    m_sfx->setEnabled(false);
    m_sfx->setToolTip(tr("Windows only"));
    sfx->addWidget(m_sfx);
    right->addWidget(UiH::card(tr("SFX module"), sfx));

    auto *other = new QVBoxLayout;
    m_showAfter = new QCheckBox(tr("Show the archive in the file manager when done"));
    m_showAfter->setChecked(st.value(QStringLiteral("NewArchive/showAfter"), false).toBool());
    other->addWidget(m_showAfter);
    right->addWidget(UiH::card(tr("Other options"), other));
    right->addStretch(1);

    cols->addLayout(left, 1);
    cols->addLayout(right, 1);
    gl->addLayout(cols, 1);
    m_tabs->addTab(general, tr("Main options"));

    // ---- advanced ----
    QWidget *adv = new QWidget;
    auto *av = new QVBoxLayout(adv);
    av->setContentsMargins(0, 10, 0, 0);
    av->setSpacing(8);
    auto *thr = new QGridLayout;
    thr->setHorizontalSpacing(14);
    thr->setVerticalSpacing(8);
    thr->addWidget(new QLabel(tr("Threads:")), 0, 0);
    m_threads = new QComboBox;
    m_threads->addItem(tr("Automatic"));
    for (int t = 1; t <= 64; t++)
        m_threads->addItem(QString::number(t));
    thr->addWidget(m_threads, 0, 1);
    thr->addWidget(new QLabel(tr("Block size:")), 1, 0);
    m_block = new QComboBox;
    m_block->addItem(tr("Default"));
    for (int b : {1, 2, 4, 8, 16, 32, 64, 128, 256})
        m_block->addItem(QStringLiteral("%1 MiB").arg(b));
    thr->addWidget(m_block, 1, 1);
    m_compat = new QCheckBox(tr("Compatible with the old KGB Archiver 2 (slower, 1 thread)"));
    thr->addWidget(m_compat, 2, 0, 1, 2);
    thr->setColumnStretch(1, 1);
    av->addWidget(UiH::card(tr("Multithreading (format KGB3)"), thr));
    m_desc = new QLabel;
    m_desc->setWordWrap(true);
    m_desc->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_desc->setMinimumHeight(110);
    auto *dl = new QVBoxLayout;
    dl->addWidget(m_desc);
    av->addWidget(UiH::card(tr("Selected method"), dl), 1);
    m_tabs->addTab(adv, tr("Advanced"));

    // ---- files ----
    QWidget *fw = new QWidget;
    auto *fl = new QVBoxLayout(fw);
    fl->setContentsMargins(0, 10, 0, 0);
    m_list = new QTreeWidget;
    m_list->setObjectName(QStringLiteral("cardList"));
    m_list->setColumnCount(2);
    m_list->setHeaderLabels({tr("Name"), tr("Location")});
    m_list->setRootIsDecorated(false);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setMinimumHeight(200);
    m_list->header()->setStretchLastSection(true);
    m_list->setColumnWidth(0, 230);
    fl->addWidget(m_list, 1);
    auto *br = new QHBoxLayout;
    br->addStretch(1);
    QPushButton *addDir = new QPushButton(tr("Add directory"));
    QPushButton *addFile = new QPushButton(tr("Add file"));
    m_remove = new QPushButton(tr("Delete"));
    br->addWidget(addDir);
    br->addWidget(addFile);
    br->addWidget(m_remove);
    fl->addLayout(br);
    m_tabs->addTab(fw, tr("Files to compress"));

    // ---- bottom ----
    auto *bottom = new QHBoxLayout;
    QLabel *memCap = new QLabel(tr("Memory usage:"));
    m_memory = new QLabel;
    bottom->addWidget(memCap);
    bottom->addWidget(m_memory);
    QHBoxLayout *btns = UiH::buttons(this, tr("Compress"), tr("Cancel"), &m_ok);
    bottom->addLayout(btns, 1);
    root->addLayout(bottom);

    // ---- initial values ----
    int algo = st.value(QStringLiteral("NewArchive/algorithm"), 7).toInt();
    m_algorithm->setCurrentIndex(algo >= 0 && algo < 10 ? algo : 7);
    int lvl = st.value(QStringLiteral("NewArchive/level"), 3).toInt();
    m_level->setCurrentIndex(lvl >= 0 && lvl < 10 ? lvl : 3);
    int t = st.value(QStringLiteral("NewArchive/threads"), 0).toInt();
    m_threads->setCurrentIndex(t >= 0 && t < m_threads->count() ? t : 0);
    int b = st.value(QStringLiteral("NewArchive/block"), 0).toInt();
    m_block->setCurrentIndex(b >= 0 && b < m_block->count() ? b : 0);
    m_compat->setChecked(st.value(QStringLiteral("NewArchive/compat"), false).toBool());

    addFiles(files);
    m_archive->setText(archivePath.isEmpty() ? suggestedArchive(files) : archivePath);

    connect(browse, &QPushButton::clicked, this, &NewArchiveDialog::browse);
    connect(recent, &QPushButton::clicked, this, [this, recent]() {
        QMenu menu(this);
        const QStringList list = Util::settings().value(QStringLiteral("recentArchives")).toStringList();
        for (const QString &p : list)
            menu.addAction(p, this, [this, p]() { m_archive->setText(p); });
        if (list.isEmpty())
            menu.addAction(tr("(empty)"))->setEnabled(false);
        menu.exec(recent->mapToGlobal(QPoint(0, recent->height())));
    });
    connect(addDir, &QPushButton::clicked, this, &NewArchiveDialog::addDirectory);
    connect(addFile, &QPushButton::clicked, this, &NewArchiveDialog::addFile);
    connect(m_remove, &QPushButton::clicked, this, &NewArchiveDialog::removeSelected);
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, &NewArchiveDialog::updateState);
    connect(m_show, &QCheckBox::toggled, this, [this](bool on) {
        m_password->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
        m_confirm->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    connect(m_algorithm, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &NewArchiveDialog::updateState);
    connect(m_level, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &NewArchiveDialog::updateState);
    connect(m_threads, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &NewArchiveDialog::updateState);
    connect(m_block, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &NewArchiveDialog::updateState);
    connect(m_compat, &QCheckBox::toggled, this, &NewArchiveDialog::updateState);
    connect(m_password, &QLineEdit::textChanged, this, &NewArchiveDialog::updateState);
    updateState();
}

QString NewArchiveDialog::suggestedArchive(const QStringList &files)
{
    if (files.isEmpty())
        return QDir::homePath() + QStringLiteral("/archive.kgb");
    QFileInfo first(files.first());
    QString dir = first.absolutePath();
    QString base = files.size() == 1 ? (first.isDir() ? first.fileName() : first.completeBaseName()) : QFileInfo(dir).fileName();
    if (base.isEmpty())
        base = QStringLiteral("archive");
    return QDir(dir).filePath(base + QStringLiteral(".kgb"));
}

int NewArchiveDialog::blockMiB() const
{
    static const int v[10] = {0, 1, 2, 4, 8, 16, 32, 64, 128, 256};
    int i = m_block->currentIndex();
    int m = (i > 0 && i < 10) ? v[i] : 0;
    if (m == 0)
        m = m_algorithm->currentIndex() == 9 ? 4 : 16;
    return m;
}

int NewArchiveDialog::threadCount() const
{
    return m_threads->currentIndex() > 0 ? m_threads->currentIndex() : 0;
}

bool NewArchiveDialog::useV3() const
{
    int a = m_algorithm->currentIndex();
    return m_kgb->isChecked() && (a >= 8 || (a == 7 && !m_compat->isChecked()));
}

unsigned NewArchiveDialog::perThreadMB() const
{
    return kgbeng::threadMB(m_algorithm->currentIndex(), m_level->currentIndex(), blockMiB());
}

unsigned long long NewArchiveDialog::neededMB() const
{
    if (useV3())
        return (unsigned long long)perThreadMB() * (threadCount() > 0 ? threadCount() : 1);
    return kgbeng::legacyMB(m_algorithm->currentIndex(), m_level->currentIndex());
}

QString NewArchiveDialog::memoryText() const
{
    if (useV3()) {
        unsigned per = perThreadMB();
        unsigned t = threadCount() > 0 ? (unsigned)threadCount() : kgbeng::autoThreads(per);
        if (t <= 1)
            return QStringLiteral("%1MB").arg(per);
        return QStringLiteral("%1%2 x %3MB = %4MB").arg(threadCount() > 0 ? QString() : QStringLiteral("~")).arg(t).arg(per).arg((unsigned long long)t * per);
    }
    return QStringLiteral("%1MB").arg(kgbeng::legacyMB(m_algorithm->currentIndex(), m_level->currentIndex()));
}

QString NewArchiveDialog::description() const
{
    int a = m_algorithm->currentIndex();
    QString d;
    if (a == 8)
        d = tr("PAQ8L in the format KGB3: the best ratio of all algorithms (especially for text and documents), but very slow and memory hungry. Needs the multithreaded format.");
    else if (a == 9)
        d = tr("Zstandard in the format KGB3: very fast compression and extraction with a good ratio, an excellent choice for big data. Needs the multithreaded format.");
    else if (a == 7)
        d = m_compat->isChecked()
                ? tr("PAQ7 in the old format KGB2: one thread, readable by the original KGB Archiver 2 (password: only the first 32 characters count, ANSI code page).")
                : tr("PAQ7 in the new multithreaded format KGB3: the data are cut into blocks compressed in parallel (the more threads, the faster, with a slightly lower ratio). Encryption: AES-256-GCM with a PBKDF2 key, file names are encrypted too. Older versions of KGB Archiver cannot open it.");
    else
        d = tr("Archive format KGB2, compatible with the original KGB Archiver 2. A single thread; the slow, very strong PAQ algorithms.");
    if (a == 8)
        d += QStringLiteral("\n") + tr("Levels (from Minimal): PAQ8L levels 1-8; Extreme and Maximum are the same as the level 8 (the highest).");
    else if (a == 9)
        d += QStringLiteral("\n") + tr("Levels (from Minimal): Zstandard levels 1, 3, 5, 7, 9, 12, 15, 17, 19, 22.");
    return d;
}

void NewArchiveDialog::updateState()
{
    int a = m_algorithm->currentIndex();
    m_level->setEnabled(a > 5);
    m_compat->setEnabled(a == 7);
    bool v3 = useV3();
    m_threads->setEnabled(v3);
    m_block->setEnabled(v3);
    m_remove->setEnabled(!m_list->selectedItems().isEmpty());
    m_memory->setText(memoryText());
    m_desc->setText(description());
    bool pw = !m_password->text().isEmpty();
    m_confirm->setEnabled(pw);
    if (pw && !v3) {
        m_pwNote->setText(tr("Note: the old KGB2 format encrypts weakly (AES-ECB, only the first 32 characters of the password count). Use PAQ7 without the compatibility option, PAQ8 or ZSTD for AES-256-GCM."));
        m_pwNote->setVisible(true);
    } else if (pw) {
        m_pwNote->setText(tr("AES-256-GCM: the file names are encrypted too."));
        m_pwNote->setVisible(true);
    } else {
        m_pwNote->setVisible(false);
    }
}

void NewArchiveDialog::browse()
{
    QString start = m_archive->text().isEmpty() ? QDir::homePath() : m_archive->text();
    QString f = QFileDialog::getSaveFileName(this, tr("New archive"), start, tr("KGB archives (*.kgb);;All files (*)"));
    if (!f.isEmpty()) {
        if (QFileInfo(f).suffix().isEmpty())
            f += QStringLiteral(".kgb");
        m_archive->setText(f);
    }
}

void NewArchiveDialog::addFiles(const QStringList &paths)
{
    QMimeDatabase db;
    for (const QString &p : paths) {
        QFileInfo fi(p);
        if (!fi.exists())
            continue;
        QString abs = fi.absoluteFilePath();
        bool dup = false;
        for (int i = 0; i < m_list->topLevelItemCount(); i++)
            if (m_list->topLevelItem(i)->data(0, Qt::UserRole).toString() == abs)
                dup = true;
        if (dup)
            continue;
        QTreeWidgetItem *it = new QTreeWidgetItem(m_list);
        it->setText(0, fi.fileName() + (fi.isDir() ? QStringLiteral("/") : QString()));
        it->setText(1, fi.absolutePath());
        it->setData(0, Qt::UserRole, abs);
        it->setToolTip(0, abs);
        it->setIcon(0, Theme::instance().fileIcon(db.mimeTypeForFile(fi, QMimeDatabase::MatchExtension), fi.isDir(), Util::isArchiveName(fi.fileName())));
    }
}

void NewArchiveDialog::addDirectory()
{
    QString d = QFileDialog::getExistingDirectory(this, tr("Select the directory to add"), QDir::homePath());
    if (!d.isEmpty())
        addFiles({d});
}

void NewArchiveDialog::addFile()
{
    addFiles(QFileDialog::getOpenFileNames(this, tr("Add file"), QDir::homePath(), tr("All files (*)")));
}

void NewArchiveDialog::removeSelected()
{
    qDeleteAll(m_list->selectedItems());
    updateState();
}

QStringList NewArchiveDialog::files() const
{
    QStringList l;
    for (int i = 0; i < m_list->topLevelItemCount(); i++)
        l << m_list->topLevelItem(i)->data(0, Qt::UserRole).toString();
    return l;
}

QString NewArchiveDialog::archivePath() const
{
    QString p = m_archive->text().trimmed();
    if (!p.isEmpty() && QFileInfo(p).suffix().isEmpty())
        p += QStringLiteral(".kgb");
    return p.isEmpty() ? p : QFileInfo(p).absoluteFilePath();
}

bool NewArchiveDialog::showAfter() const { return m_showAfter->isChecked(); }

kgbeng::JobSpec NewArchiveDialog::spec() const
{
    kgbeng::JobSpec s;
    s.kind = kgbeng::JobSpec::Create;
    s.archive = archivePath().toStdString();
    for (const QString &f : files())
        s.inputs.push_back(f.toStdString());
    s.algorithm = m_algorithm->currentIndex();
    s.mode = m_level->currentIndex();
    s.compat = m_compat->isChecked();
    s.threads = useV3() ? threadCount() : 0;
    s.blockMiB = (useV3() && m_block->currentIndex() > 0) ? blockMiB() : 0;
    s.password = m_password->text().toStdString();
    return s;
}

void NewArchiveDialog::setArchivePath(const QString &p) { m_archive->setText(p); }
void NewArchiveDialog::setAlgorithm(int a) { m_algorithm->setCurrentIndex(a); }
void NewArchiveDialog::setLevel(int l) { m_level->setCurrentIndex(l); }
void NewArchiveDialog::setCompat(bool on) { m_compat->setChecked(on); }
void NewArchiveDialog::setThreads(int t) { m_threads->setCurrentIndex(t); }
void NewArchiveDialog::setBlockMiB(int mib)
{
    int idx = 0;
    static const int v[10] = {0, 1, 2, 4, 8, 16, 32, 64, 128, 256};
    for (int i = 1; i < 10; i++)
        if (v[i] == mib)
            idx = i;
    m_block->setCurrentIndex(idx);
}
void NewArchiveDialog::setPassword(const QString &password, const QString &confirm)
{
    m_password->setText(password);
    m_confirm->setText(confirm);
}
void NewArchiveDialog::setCurrentTab(int index) { m_tabs->setCurrentIndex(index); }

bool NewArchiveDialog::validate()
{
    QString path = archivePath();
    if (path.length() < 4 || QFileInfo(path).fileName().isEmpty() || QFileInfo(path).isDir()) {
        QMessageBox::warning(this, tr("KGB Archiver"), tr("Provide the archive name!"));
        m_tabs->setCurrentIndex(0);
        m_archive->setFocus();
        return false;
    }
    if (m_list->topLevelItemCount() == 0) {
        QMessageBox::warning(this, tr("KGB Archiver"), tr("Select the files to compress!"));
        m_tabs->setCurrentIndex(2);
        return false;
    }
    if (m_password->text() != m_confirm->text()) {
        QMessageBox::warning(this, tr("KGB Archiver"), tr("The passwords do not match."));
        m_tabs->setCurrentIndex(0);
        m_confirm->setFocus();
        return false;
    }
    QFileInfo dir(QFileInfo(path).absolutePath());
    if (!dir.isDir() || !dir.isWritable()) {
        QMessageBox::warning(this, tr("KGB Archiver"), tr("Cannot create the archive in the directory %1.").arg(dir.absoluteFilePath()));
        m_tabs->setCurrentIndex(0);
        return false;
    }
    // memory (the same rules as the Windows program)
    unsigned long long need = neededMB();
    unsigned long long avail = kgbeng::availableCommitMB();
    unsigned long long total = kgbeng::totalMemoryMB();
    if (avail && need > avail) {
        // not even the free memory and swap hold it
        QMessageBox::critical(this, QStringLiteral("KGB Archiver 2"), tr("There is not enough free memory to continue, close unused windows and applications and try again."));
        return false;
    }
    if (total && need > total * 3 / 4) {
        if (QMessageBox::question(this, QStringLiteral("KGB Archiver 2"),
                                  tr("The compression will need over 75% of your physical memory, which may slow your computer down drastically. Do you want to continue?"),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return false;
    }
    if (QFileInfo::exists(path)) {
        if (QMessageBox::question(this, QStringLiteral("KGB Archiver 2"), tr("The file %1 already exists. Do you want to overwrite it?").arg(QFileInfo(path).fileName()),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return false;
    }
    return true;
}

void NewArchiveDialog::saveSettings() const
{
    QSettings &st = Util::settings();
    st.setValue(QStringLiteral("NewArchive/algorithm"), m_algorithm->currentIndex());
    st.setValue(QStringLiteral("NewArchive/level"), m_level->currentIndex());
    st.setValue(QStringLiteral("NewArchive/threads"), m_threads->currentIndex());
    st.setValue(QStringLiteral("NewArchive/block"), m_block->currentIndex());
    st.setValue(QStringLiteral("NewArchive/compat"), m_compat->isChecked());
    st.setValue(QStringLiteral("NewArchive/showAfter"), m_showAfter->isChecked());
}

void NewArchiveDialog::accept()
{
    if (!validate())
        return;
    saveSettings();
    QDialog::accept();
}
