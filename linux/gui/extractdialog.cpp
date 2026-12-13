#include "extractdialog.h"
#include "theme.h"
#include "uihelpers.h"
#include "util.h"
#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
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

QString ExtractDialog::defaultDestination(const QString &archivePath)
{
    QFileInfo fi(archivePath);
    QString base = fi.completeBaseName();
    if (base.isEmpty())
        base = QStringLiteral("extracted");
    return QDir(fi.absolutePath()).filePath(base);
}

ExtractDialog::ExtractDialog(const QString &archivePath, const kgbeng::ArchiveInfo &info, const QString &password, const QStringList &preselected, QWidget *parent)
    : QDialog(parent), m_archive(archivePath), m_info(info)
{
    setWindowTitle(tr("Extract archive"));
    setMinimumWidth(560);
    QSettings &st = Util::settings();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 10, 14, 12);
    root->setSpacing(8);
    m_tabs = new QTabWidget;
    root->addWidget(m_tabs, 1);

    QWidget *general = new QWidget;
    auto *gl = new QVBoxLayout(general);
    gl->setContentsMargins(0, 10, 0, 0);
    gl->setSpacing(8);

    auto *destRow = new QHBoxLayout;
    m_dest = new QLineEdit(defaultDestination(archivePath));
    destRow->addWidget(m_dest, 1);
    QPushButton *browse = new QPushButton(QStringLiteral("..."));
    browse->setMinimumWidth(0);
    browse->setFixedWidth(36);
    destRow->addWidget(browse);
    QPushButton *recent = new QPushButton(QStringLiteral("»"));
    recent->setMinimumWidth(0);
    recent->setFixedWidth(30);
    recent->setToolTip(tr("Recent destinations"));
    destRow->addWidget(recent);
    gl->addWidget(UiH::card(tr("Extract to:"), destRow));

    if (info.encrypted) {
        auto *pw = new QHBoxLayout;
        m_password = new QLineEdit(password);
        m_password->setEchoMode(QLineEdit::Password);
        m_show = new QCheckBox(tr("Show"));
        pw->addWidget(m_password, 1);
        pw->addWidget(m_show);
        gl->addWidget(UiH::card(tr("Password"), pw));
        connect(m_show, &QCheckBox::toggled, this, [this](bool on) { m_password->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password); });
    }

    auto *cols = new QHBoxLayout;
    cols->setSpacing(8);
    auto *ow = new QVBoxLayout;
    m_never = new QRadioButton(tr("Never overwrite"));
    m_ask = new QRadioButton(tr("Ask before overwriting"));
    m_all = new QRadioButton(tr("Overwrite all"));
    ow->addWidget(m_never);
    ow->addWidget(m_ask);
    ow->addWidget(m_all);
    int mode = st.value(QStringLiteral("Extract/overwrite"), ExtractOptions::Ask).toInt();
    (mode == ExtractOptions::Never ? m_never : (mode == ExtractOptions::All ? m_all : m_ask))->setChecked(true);
    cols->addWidget(UiH::card(tr("Overwrite mode"), ow), 1);
    auto *oth = new QVBoxLayout;
    m_open = new QCheckBox(tr("Open the directory after extraction"));
    m_open->setChecked(st.value(QStringLiteral("Extract/open"), false).toBool());
    m_delete = new QCheckBox(tr("Move the archive to the trash after extraction"));
    oth->addWidget(m_open);
    oth->addWidget(m_delete);
    oth->addStretch(1);
    cols->addWidget(UiH::card(tr("Other options"), oth), 1);
    gl->addLayout(cols);
    gl->addStretch(1);
    m_tabs->addTab(general, tr("Main options"));

    if (info.listAvailable) {
        QWidget *fw = new QWidget;
        auto *fl = new QVBoxLayout(fw);
        fl->setContentsMargins(0, 10, 0, 0);
        m_files = new QTreeWidget;
        m_files->setObjectName(QStringLiteral("cardList"));
        m_files->setColumnCount(2);
        m_files->setHeaderLabels({tr("Name"), tr("Size")});
        m_files->setRootIsDecorated(false);
        m_files->setMinimumHeight(200);
        m_files->setColumnWidth(0, 360);
        QMimeDatabase db;
        for (const kgbeng::Entry &e : info.entries) {
            if (e.isDir)
                continue;
            QString p = QString::fromStdString(e.path);
            QTreeWidgetItem *it = new QTreeWidgetItem(m_files);
            it->setText(0, p);
            it->setText(1, Util::formatSize(e.size));
            it->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
            it->setData(0, Qt::UserRole, p);
            bool on = preselected.isEmpty();
            for (const QString &s : preselected)
                if (p == s || p.startsWith(s + QLatin1Char('/')))
                    on = true;
            it->setCheckState(0, on ? Qt::Checked : Qt::Unchecked);
            it->setIcon(0, Theme::instance().fileIcon(db.mimeTypeForFile(QFileInfo(p).fileName(), QMimeDatabase::MatchExtension), false, false));
        }
        fl->addWidget(m_files, 1);
        auto *row = new QHBoxLayout;
        row->addStretch(1);
        QPushButton *all = new QPushButton(tr("Select all"));
        QPushButton *none = new QPushButton(tr("Select none"));
        row->addWidget(all);
        row->addWidget(none);
        fl->addLayout(row);
        connect(all, &QPushButton::clicked, this, [this]() {
            for (int i = 0; i < m_files->topLevelItemCount(); i++) m_files->topLevelItem(i)->setCheckState(0, Qt::Checked);
        });
        connect(none, &QPushButton::clicked, this, [this]() {
            for (int i = 0; i < m_files->topLevelItemCount(); i++) m_files->topLevelItem(i)->setCheckState(0, Qt::Unchecked);
        });
        m_tabs->addTab(fw, tr("Files to extract"));
    }

    root->addLayout(UiH::buttons(this, tr("Extract"), tr("Cancel")));

    connect(browse, &QPushButton::clicked, this, [this]() {
        QString d = QFileDialog::getExistingDirectory(this, tr("Select the directory to extract to"), m_dest->text());
        if (!d.isEmpty())
            m_dest->setText(d);
    });
    connect(recent, &QPushButton::clicked, this, [this, recent]() {
        QMenu menu(this);
        const QStringList list = Util::settings().value(QStringLiteral("recentDestinations")).toStringList();
        for (const QString &p : list)
            menu.addAction(p, this, [this, p]() { m_dest->setText(p); });
        if (list.isEmpty())
            menu.addAction(tr("(empty)"))->setEnabled(false);
        menu.exec(recent->mapToGlobal(QPoint(0, recent->height())));
    });
}

void ExtractDialog::setDestination(const QString &d) { m_dest->setText(d); }
void ExtractDialog::setOverwrite(int mode)
{
    (mode == ExtractOptions::Never ? m_never : (mode == ExtractOptions::All ? m_all : m_ask))->setChecked(true);
}
void ExtractDialog::setPassword(const QString &p)
{
    if (m_password)
        m_password->setText(p);
}
void ExtractDialog::setCurrentTab(int index) { m_tabs->setCurrentIndex(index); }

ExtractOptions ExtractDialog::options() const
{
    ExtractOptions o;
    o.destination = QDir::cleanPath(QFileInfo(m_dest->text().trimmed()).absoluteFilePath());
    o.password = m_password ? m_password->text() : QString();
    o.overwrite = m_never->isChecked() ? ExtractOptions::Never : (m_all->isChecked() ? ExtractOptions::All : ExtractOptions::Ask);
    o.openDestination = m_open->isChecked();
    o.deleteArchive = m_delete->isChecked();
    if (m_files) {
        QStringList sel;
        bool all = true;
        for (int i = 0; i < m_files->topLevelItemCount(); i++) {
            QTreeWidgetItem *it = m_files->topLevelItem(i);
            if (it->checkState(0) == Qt::Checked)
                sel << it->data(0, Qt::UserRole).toString();
            else
                all = false;
        }
        if (!all)
            o.selection = sel;
    }
    return o;
}

bool ExtractDialog::validate()
{
    if (m_dest->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("KGB Archiver"), tr("Provide the directory to extract to!"));
        m_tabs->setCurrentIndex(0);
        m_dest->setFocus();
        return false;
    }
    if (m_info.encrypted && m_password && m_password->text().isEmpty()) {
        QMessageBox::warning(this, tr("KGB Archiver"), tr("This archive is protected with a password, provide it!"));
        m_tabs->setCurrentIndex(0);
        m_password->setFocus();
        return false;
    }
    if (m_files && options().selection.isEmpty()) {
        bool anyChecked = false;
        for (int i = 0; i < m_files->topLevelItemCount(); i++)
            if (m_files->topLevelItem(i)->checkState(0) == Qt::Checked)
                anyChecked = true;
        if (m_files->topLevelItemCount() > 0 && !anyChecked) {
            QMessageBox::warning(this, tr("KGB Archiver"), tr("Select the files to extract!"));
            m_tabs->setCurrentIndex(1);
            return false;
        }
    }
    if (m_info.version == 3) {
        unsigned long long need = kgbeng::threadMB(m_info.algorithm, m_info.mode, (int)m_info.blockMiB);
        unsigned long long total = kgbeng::totalMemoryMB();
        unsigned long long avail = kgbeng::availableCommitMB();
        if (avail && need > avail) {
            QMessageBox::critical(this, QStringLiteral("KGB Archiver 2"), tr("There is not enough free memory to continue, close unused windows and applications and try again."));
            return false;
        }
        if (total && need > total * 3 / 4 &&
            QMessageBox::question(this, QStringLiteral("KGB Archiver 2"),
                                  tr("The decompression will need over 75% of your physical memory, which may slow your computer down drastically. Do you want to continue?"),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return false;
    }
    return true;
}

void ExtractDialog::accept()
{
    if (!validate())
        return;
    QSettings &st = Util::settings();
    ExtractOptions o = options();
    st.setValue(QStringLiteral("Extract/overwrite"), o.overwrite);
    st.setValue(QStringLiteral("Extract/open"), o.openDestination);
    QStringList rec = st.value(QStringLiteral("recentDestinations")).toStringList();
    rec.removeAll(o.destination);
    rec.prepend(o.destination);
    while (rec.size() > 10)
        rec.removeLast();
    st.setValue(QStringLiteral("recentDestinations"), rec);
    QDialog::accept();
}
