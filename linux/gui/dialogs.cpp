#include "dialogs.h"
#include "theme.h"
#include "uihelpers.h"
#include "util.h"
#include <QCheckBox>
#include <QDateTimeEdit>
#include <QDir>
#include <QFile>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QPlainTextEdit>
#include <QTabWidget>
#include <QVBoxLayout>
#include <sys/stat.h>
#include <fcntl.h>

//---------------------------------------------------------------------------------------------------------------
// password
//---------------------------------------------------------------------------------------------------------------

PasswordDialog::PasswordDialog(QWidget *parent, const QString &archiveName, const QString &note) : QDialog(parent)
{
    setWindowTitle(tr("Password protected archive"));
    setMinimumWidth(340);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(10);
    auto *lay = new QVBoxLayout;
    lay->setSpacing(8);
    if (!archiveName.isEmpty()) {
        QLabel *n = new QLabel(archiveName);
        n->setObjectName(QStringLiteral("muted"));
        lay->addWidget(n);
    }
    m_edit = new QLineEdit;
    m_edit->setEchoMode(QLineEdit::Password);
    lay->addWidget(m_edit);
    QCheckBox *show = new QCheckBox(tr("Show"));
    connect(show, &QCheckBox::toggled, this, [this](bool on) { m_edit->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password); });
    lay->addWidget(show);
    if (!note.isEmpty()) {
        QLabel *e = new QLabel(note);
        e->setObjectName(QStringLiteral("err"));
        e->setWordWrap(true);
        lay->addWidget(e);
    }
    root->addWidget(UiH::card(tr("Please enter the password:"), lay));
    root->addLayout(UiH::buttons(this, tr("OK"), tr("Cancel")));
    m_edit->setFocus();
}

QString PasswordDialog::password() const { return m_edit->text(); }
void PasswordDialog::setPassword(const QString &p) { m_edit->setText(p); }

bool PasswordDialog::ask(QWidget *parent, const QString &archiveName, QString &password, const QString &note)
{
    PasswordDialog d(parent, archiveName, note);
    if (d.exec() != QDialog::Accepted)
        return false;
    password = d.password();
    return true;
}

//---------------------------------------------------------------------------------------------------------------
// overwrite
//---------------------------------------------------------------------------------------------------------------

static QWidget *fileCard(const QString &title, const QIcon &icon, const QString &size, const QString &date, bool titleIsName)
{
    Q_UNUSED(titleIsName);
    auto *lay = new QGridLayout;
    lay->setHorizontalSpacing(12);
    QLabel *ic = new QLabel;
    ic->setPixmap(icon.pixmap(32, 32));
    ic->setFixedSize(36, 36);
    lay->addWidget(ic, 0, 0, 2, 1, Qt::AlignTop);
    lay->addWidget(new QLabel(size), 0, 1);
    lay->addWidget(new QLabel(date), 1, 1);
    lay->setColumnStretch(2, 1);
    return UiH::card(title, lay);
}

OverwriteDialog::OverwriteDialog(const QFileInfo &existing, const kgbeng::Entry &incoming, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Confirm file overwrite"));
    setMinimumWidth(430);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(10);
    QMimeType mt = QMimeDatabase().mimeTypeForFile(existing, QMimeDatabase::MatchExtension);
    QIcon icon = Theme::instance().fileIcon(mt, false, false);
    root->addWidget(fileCard(tr("Do you want to overwrite the existing file %1").arg(existing.fileName()), icon, Util::formatSize((quint64)existing.size()),
                             Util::formatDateIso(existing.lastModified()), true));
    root->addWidget(fileCard(tr("with the following one?"), icon, Util::formatSize(incoming.size),
                             incoming.mtime ? Util::formatDateIso(QDateTime::fromSecsSinceEpoch(incoming.mtime)) : QString(), false));
    auto *row = new QHBoxLayout;
    struct B { QString text; Choice c; } bs[] = {{tr("Yes to all"), YesToAll}, {tr("Yes"), Yes}, {tr("No"), No}, {tr("No to all"), NoToAll}};
    for (const B &b : bs) {
        QPushButton *p = new QPushButton(b.text);
        p->setMinimumWidth(80);
        if (b.c == Yes)
            p->setDefault(true);
        Choice c = b.c;
        connect(p, &QPushButton::clicked, this, [this, c]() { m_choice = c; accept(); });
        row->addWidget(p);
    }
    root->addLayout(row);
}

//---------------------------------------------------------------------------------------------------------------
// columns
//---------------------------------------------------------------------------------------------------------------

ColumnsDialog::ColumnsDialog(const QList<bool> &visible, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Select columns"));
    setMinimumWidth(280);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(10);
    auto *lay = new QVBoxLayout;
    lay->setSpacing(6);
    const QStringList names = {tr("Name"), tr("Size"), tr("Type"), tr("Created"), tr("Last modified"), tr("Last accessed"), tr("Attributes")};
    for (int i = 0; i < names.size(); i++) {
        QCheckBox *b = new QCheckBox(names[i]);
        b->setChecked(i < visible.size() ? visible[i] : true);
        if (i == 0) {
            b->setChecked(true);
            b->setEnabled(false);
        }
        lay->addWidget(b);
        m_boxes << b;
    }
    root->addWidget(UiH::card(tr("Select columns"), lay));
    root->addLayout(UiH::buttons(this, tr("OK"), tr("Cancel")));
}

QList<bool> ColumnsDialog::visible() const
{
    QList<bool> v;
    for (QCheckBox *b : m_boxes)
        v << b->isChecked();
    return v;
}

//---------------------------------------------------------------------------------------------------------------
// archive information
//---------------------------------------------------------------------------------------------------------------

static void addRow(QGridLayout *g, int row, const QString &caption, const QString &value, bool bold = false)
{
    QLabel *c = new QLabel(caption);
    QLabel *v = new QLabel(value);
    v->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->setWordWrap(true);
    if (bold) {
        QFont f = c->font();
        f.setBold(true);
        c->setFont(f);
        v->setFont(f);
    }
    g->addWidget(c, row, 0);
    g->addWidget(v, row, 1);
}

InformationDialog::InformationDialog(const QString &archivePath, const kgbeng::ArchiveInfo &info, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Information"));
    setMinimumWidth(400);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(10);

    QLabel *path = new QLabel(archivePath);
    path->setObjectName(QStringLiteral("muted"));
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    root->addWidget(path);

    auto *g1 = new QGridLayout;
    g1->setVerticalSpacing(8);
    g1->setColumnStretch(1, 1);
    int r = 0;
    QString ver;
    if (info.version == 3)
        ver = tr("v3 (KGB3, %1 MiB)").arg(info.blockMiB);
    else if (info.version == 2)
        ver = tr("v2 (KGB2)");
    else
        ver = tr("v1 (KGB1)");
    addRow(g1, r++, tr("Archive type:"), info.sfx ? tr("KGB (self-extracting)") : QStringLiteral("KGB"), true);
    addRow(g1, r++, tr("Archive version:"), ver);
    addRow(g1, r++, tr("Compression algorithm:"), Util::algorithmShortName(info.algorithm));
    if (info.algorithm > 0) {
        bool levels = info.version == 3 || info.algorithm >= 6;
        addRow(g1, r++, tr("Compression level:"), levels ? Util::levelName(info.mode) : tr("not applicable"));
    }
    QString prot = !info.encrypted ? tr("None") : (info.version == 3 ? tr("AES-256-GCM") : tr("AES-256 (KGB2, weak)"));
    addRow(g1, r++, tr("Password protection:"), prot);
    root->addWidget(UiH::card(tr("Main information"), g1));

    auto *g2 = new QGridLayout;
    g2->setVerticalSpacing(8);
    g2->setColumnStretch(1, 1);
    r = 0;
    if (info.listAvailable) {
        addRow(g2, r++, tr("Number of files:"), QLocale().toString(info.fileCount));
        if (info.version == 3)
            addRow(g2, r++, tr("Number of directories:"), QLocale().toString(info.dirCount));
        addRow(g2, r++, tr("Size before compression:"), Util::formatSize(info.totalBytes));
    } else {
        addRow(g2, r++, tr("Number of files:"), tr("unknown (the file list is encrypted)"));
    }
    addRow(g2, r++, tr("Compressed size:"), Util::formatSize(info.archiveBytes));
    if (info.listAvailable && info.totalBytes > 0)
        addRow(g2, r++, tr("Ratio:"), QLocale().toString((double)info.archiveBytes * 100.0 / (double)info.totalBytes, 'f', 1) + QLatin1Char('%'), true);
    root->addWidget(UiH::card(tr("Files"), g2));
    root->addLayout(UiH::buttons(this, tr("OK"), QString()));
}

//---------------------------------------------------------------------------------------------------------------
// properties
//---------------------------------------------------------------------------------------------------------------

PropertiesDialog::PropertiesDialog(const QFileInfo &fi, QWidget *parent) : QDialog(parent), m_file(fi)
{
    QMimeType mt = QMimeDatabase().mimeTypeForFile(fi, QMimeDatabase::MatchExtension);
    buildUi(Theme::instance().fileIcon(mt, fi.isDir(), Util::isArchiveName(fi.fileName())), fi.fileName(), Util::typeDescription(fi), fi.isDir() ? 0 : (quint64)fi.size(),
            fi.absolutePath(), fi.birthTime(), fi.lastModified(), fi.lastRead(), true);
}

PropertiesDialog::PropertiesDialog(const kgbeng::Entry &e, QWidget *parent) : QDialog(parent)
{
    QString name = QString::fromStdString(e.path);
    QFileInfo fi(name);
    QMimeType mt = QMimeDatabase().mimeTypeForFile(fi.fileName(), QMimeDatabase::MatchExtension);
    QString type = e.isDir ? tr("Directory") : Util::typeDescription(QFileInfo(fi.fileName()));
    auto dt = [](int64_t t) { return t ? QDateTime::fromSecsSinceEpoch(t) : QDateTime(); };
    buildUi(Theme::instance().fileIcon(mt, e.isDir, false), fi.fileName(), type, e.size, fi.path() == QLatin1String(".") ? QString() : fi.path(), dt(e.ctime), dt(e.mtime), dt(e.atime), false);
    // Windows attributes stored in the archive
    QVBoxLayout *root = qobject_cast<QVBoxLayout *>(layout());
    auto *g = new QGridLayout;
    struct A { QString text; uint32_t bit; } as[] = {{tr("Read only"), kgbeng::AttrReadOnly}, {tr("Hidden"), kgbeng::AttrHidden}, {tr("Archive"), kgbeng::AttrArchive}, {tr("System"), kgbeng::AttrSystem}};
    int i = 0;
    for (const A &a : as) {
        QCheckBox *b = new QCheckBox(a.text);
        b->setChecked(e.attrib & a.bit);
        b->setEnabled(false);
        g->addWidget(b, i / 2, i % 2);
        i++;
    }
    root->insertWidget(root->count() - 1, UiH::card(tr("Attributes"), g));
}

void PropertiesDialog::buildUi(const QIcon &icon, const QString &name, const QString &type, quint64 size, const QString &location,
                               const QDateTime &created, const QDateTime &modified, const QDateTime &accessed, bool editable)
{
    m_editable = editable;
    setWindowTitle(tr("Properties: %1").arg(name));
    setMinimumWidth(440);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(10);

    auto *g = new QGridLayout;
    g->setHorizontalSpacing(12);
    g->setVerticalSpacing(6);
    QLabel *ic = new QLabel;
    ic->setPixmap(icon.pixmap(40, 40));
    ic->setFixedSize(46, 46);
    g->addWidget(ic, 0, 0, 2, 1, Qt::AlignTop);
    m_name = new QLineEdit(name);
    m_name->setReadOnly(!editable);
    g->addWidget(m_name, 0, 1, 1, 2);
    g->addWidget(new QLabel(type), 1, 1, 1, 2);
    g->addWidget(new QLabel(tr("Size:")), 2, 1);
    g->addWidget(new QLabel(Util::formatSize(size) + QStringLiteral(" (") + QLocale().toString(size) + QStringLiteral(" B)")), 2, 2);
    g->addWidget(new QLabel(tr("Location:")), 3, 1);
    QLabel *loc = new QLabel(location);
    loc->setTextInteractionFlags(Qt::TextSelectableByMouse);
    loc->setWordWrap(true);
    g->addWidget(loc, 3, 2);
    g->setColumnStretch(2, 1);
    root->addWidget(UiH::card(tr("File"), g));

    auto *d = new QGridLayout;
    d->setHorizontalSpacing(12);
    d->setVerticalSpacing(6);
    d->addWidget(new QLabel(tr("Created:")), 0, 0);
    d->addWidget(new QLabel(created.isValid() ? Util::formatDateIso(created) : tr("not available")), 0, 1);
    d->addWidget(new QLabel(tr("Last modified:")), 1, 0);
    m_modified = new QDateTimeEdit(modified.isValid() ? modified : QDateTime::fromSecsSinceEpoch(0));
    m_modified->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    m_modified->setReadOnly(!editable);
    d->addWidget(m_modified, 1, 1);
    d->addWidget(new QLabel(tr("Last accessed:")), 2, 0);
    m_accessed = new QDateTimeEdit(accessed.isValid() ? accessed : QDateTime::fromSecsSinceEpoch(0));
    m_accessed->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    m_accessed->setReadOnly(!editable);
    d->addWidget(m_accessed, 2, 1);
    d->setColumnStretch(1, 1);
    root->addWidget(UiH::card(tr("Dates"), d));
    if (!modified.isValid()) {
        m_modified->setEnabled(false);
        m_accessed->setEnabled(false);
    }

    if (editable) {
        auto *p = new QGridLayout;
        p->setHorizontalSpacing(24);
        p->setVerticalSpacing(4);
        const QStringList who = {tr("Owner"), tr("Group"), tr("Others")};
        const QStringList what = {tr("Read"), tr("Write"), tr("Execute")};
        for (int c = 0; c < 3; c++)
            p->addWidget(new QLabel(who[c]), 0, c + 1);
        static const QFileDevice::Permission bits[3][3] = {
            {QFileDevice::ReadOwner, QFileDevice::ReadGroup, QFileDevice::ReadOther},
            {QFileDevice::WriteOwner, QFileDevice::WriteGroup, QFileDevice::WriteOther},
            {QFileDevice::ExeOwner, QFileDevice::ExeGroup, QFileDevice::ExeOther}};
        for (int r = 0; r < 3; r++) {
            p->addWidget(new QLabel(what[r]), r + 1, 0);
            for (int c = 0; c < 3; c++) {
                QCheckBox *b = new QCheckBox;
                b->setChecked(m_file.permissions() & bits[r][c]);
                p->addWidget(b, r + 1, c + 1);
                m_perm << b;
            }
        }
        p->setColumnStretch(4, 1);
        root->addWidget(UiH::card(tr("Permissions"), p));
    }
    root->addLayout(UiH::buttons(this, tr("OK"), editable ? tr("Cancel") : QString()));
}

bool PropertiesDialog::apply()
{
    if (!m_editable)
        return true;
    QString path = m_file.absoluteFilePath();
    QString newName = m_name->text().trimmed();
    if (newName.isEmpty() || newName.contains(QLatin1Char('/'))) {
        QMessageBox::warning(this, tr("Properties"), tr("The name is not valid."));
        return false;
    }
    // permissions
    static const QFileDevice::Permission bits[3][3] = {
        {QFileDevice::ReadOwner, QFileDevice::ReadGroup, QFileDevice::ReadOther},
        {QFileDevice::WriteOwner, QFileDevice::WriteGroup, QFileDevice::WriteOther},
        {QFileDevice::ExeOwner, QFileDevice::ExeGroup, QFileDevice::ExeOther}};
    QFileDevice::Permissions perms;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            if (m_perm.value(r * 3 + c) && m_perm[r * 3 + c]->isChecked())
                perms |= bits[r][c];
    if (m_perm.size() == 9 && perms != m_file.permissions() && !QFile::setPermissions(path, perms)) {
        QMessageBox::warning(this, tr("Properties"), tr("Cannot change the permissions."));
        return false;
    }
    // times
    if (m_modified->isEnabled() && (m_modified->dateTime() != m_file.lastModified() || m_accessed->dateTime() != m_file.lastRead())) {
        struct timespec ts[2];
        ts[0].tv_sec = (time_t)m_accessed->dateTime().toSecsSinceEpoch();
        ts[0].tv_nsec = 0;
        ts[1].tv_sec = (time_t)m_modified->dateTime().toSecsSinceEpoch();
        ts[1].tv_nsec = 0;
        if (utimensat(AT_FDCWD, QFile::encodeName(path).constData(), ts, 0) != 0) {
            QMessageBox::warning(this, tr("Properties"), tr("Cannot change the dates."));
            return false;
        }
    }
    // name last
    m_newPath = path;
    if (newName != m_file.fileName()) {
        QString np = m_file.absolutePath() + QLatin1Char('/') + newName;
        if (QFileInfo::exists(np)) {
            QMessageBox::warning(this, tr("Properties"), tr("A file with this name already exists."));
            return false;
        }
        if (!QFile::rename(path, np)) {
            QMessageBox::warning(this, tr("Properties"), tr("Cannot rename the file."));
            return false;
        }
        m_newPath = np;
    }
    return true;
}

void PropertiesDialog::accept()
{
    if (!apply())
        return;
    QDialog::accept();
}

//---------------------------------------------------------------------------------------------------------------
// About
//---------------------------------------------------------------------------------------------------------------

AboutDialog::AboutDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("About KGB Archiver 2"));
    setMinimumSize(640, 580);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 16);
    root->setSpacing(12);

    auto *top = new QHBoxLayout;
    top->setSpacing(18);
    QLabel *logo = new QLabel;
    QIcon app(QStringLiteral(":/icons/hicolor/128x128/apps/kgb-archiver.png"));
    logo->setPixmap(app.pixmap(80, 80));
    logo->setFixedSize(84, 84);
    top->addWidget(logo, 0, Qt::AlignTop);
    auto *info = new QVBoxLayout;
    info->setSpacing(4);
    QLabel *title = new QLabel(QStringLiteral("KGB Archiver %1").arg(QStringLiteral(KGB_VERSION)));
    QFont f = title->font();
    f.setPointSizeF(f.pointSizeF() * 1.9);
    f.setBold(true);
    title->setFont(f);
    info->addWidget(title);
    QLabel *ed = new QLabel(tr("Modernized edition"));
    QFont f2 = ed->font();
    f2.setPointSizeF(f2.pointSizeF() * 1.2);
    ed->setFont(f2);
    info->addWidget(ed);
    info->addSpacing(6);
    info->addWidget(new QLabel(tr("Original author: Tomasz Pawlak  |  © 2005-2007")));
    QLabel *lic = new QLabel(tr("Free software licensed under the GNU General Public License (GPL)."));
    lic->setWordWrap(true);
    info->addWidget(lic);
    info->addWidget(new QLabel(tr("Qt %1 (LGPLv3)").arg(QString::fromLatin1(qVersion()))));
    info->addStretch(1);
    top->addLayout(info, 1);
    root->addLayout(top);

    QTabWidget *tabs = new QTabWidget;
    QPlainTextEdit *credits = new QPlainTextEdit;
    credits->setReadOnly(true);
    credits->setPlainText(tr("KGB Archiver 2 was written by Tomasz Pawlak (2005-2007). This edition modernizes the user interface, the build and the archive engine.\n\n"
                             "Third party components:\n\n"
                             "  Compression algorithms PAQ1-PAQ8 - Matt Mahoney\n"
                             "  Zstandard - Meta Platforms, Inc. and affiliates (BSD license)\n"
                             "  Encryption algorithm AES - Chris Lomont\n"
                             "  User interface toolkit Qt - The Qt Company Ltd. and other contributors (LGPLv3)\n"
                             "  Icons - drawn for this project (GPL)"));
    tabs->addTab(credits, tr("Authors"));
    QPlainTextEdit *licence = new QPlainTextEdit;
    licence->setReadOnly(true);
    QFile lf(QStringLiteral(":/legal/LICENSE"));
    if (lf.open(QIODevice::ReadOnly))
        licence->setPlainText(QString::fromUtf8(lf.readAll()));
    tabs->addTab(licence, tr("License"));
    root->addWidget(tabs, 1);

    QLabel *p1 = new QLabel(tr("Project page: %1").arg(QStringLiteral("<a href=\"https://github.com/awatarpc123/kgb-archiver-modernized\">https://github.com/awatarpc123/kgb-archiver-modernized</a>")));
    p1->setOpenExternalLinks(true);
    p1->setTextInteractionFlags(Qt::TextBrowserInteraction);
    QLabel *p2 = new QLabel(tr("Original project: %1").arg(QStringLiteral("<a href=\"https://sourceforge.net/projects/kgbarchiver/\">https://sourceforge.net/projects/kgbarchiver/</a>")));
    p2->setOpenExternalLinks(true);
    p2->setTextInteractionFlags(Qt::TextBrowserInteraction);
    // the links have rows of their own (they may be long), the button is on a separate row below
    p1->setWordWrap(true);
    p2->setWordWrap(true);
    root->addWidget(p1);
    root->addWidget(p2);
    auto *bottom = new QHBoxLayout;
    bottom->addStretch(1);
    QPushButton *ok = new QPushButton(tr("OK"));
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    bottom->addWidget(ok);
    root->addLayout(bottom);
}
