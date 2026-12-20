#include "operations.h"
#include "dialogs.h"
#include "progressdialog.h"
#include "util.h"
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QStorageInfo>
#include <QUrl>

namespace Ops {

QStringList recentArchives()
{
    return Util::settings().value(QStringLiteral("recentArchives")).toStringList();
}

void addRecent(const QString &path)
{
    QSettings &st = Util::settings();
    QStringList l = st.value(QStringLiteral("recentArchives")).toStringList();
    QString p = QFileInfo(path).absoluteFilePath();
    l.removeAll(p);
    l.prepend(p);
    int n = st.value(QStringLiteral("General/recentCount"), 10).toInt();
    while (l.size() > qMax(0, n))
        l.removeLast();
    st.setValue(QStringLiteral("recentArchives"), l);
}

void openInFileManager(const QString &path)
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

OpenResult open(QWidget *parent, const QString &path, OpenedArchive &out, const QString &password, bool report)
{
    out = OpenedArchive();
    out.path = QFileInfo(path).absoluteFilePath();
    QString pw = password;
    QString note;
    for (;;) {
        std::string detail;
        int rc = kgbeng::openArchive(out.path.toStdString(), pw.toStdString(), out.info, detail);
        if (rc == 0 && out.info.encrypted && !out.info.listAvailable) {
            // an encrypted KGB3 archive: the file list needs the password
            if (!PasswordDialog::ask(parent, QFileInfo(out.path).fileName(), pw, note)) {
                out.locked = true;
                return Locked;
            }
            continue;
        }
        if (rc == kgbeng::ErrWrongPassword || rc == kgbeng::ErrAuthFailed) {
            if (!password.isEmpty() || !report) {
                if (report)
                    QMessageBox::warning(parent, QStringLiteral("KGB Archiver"), Util::errorText(rc, QString::fromStdString(detail)));
                out.locked = true;
                return Failed;
            }
            note = Util::errorText(kgbeng::ErrWrongPassword, QString());
            if (!PasswordDialog::ask(parent, QFileInfo(out.path).fileName(), pw, note)) {
                out.locked = true;
                return Locked;
            }
            continue;
        }
        if (rc != 0) {
            if (report)
                QMessageBox::warning(parent, QStringLiteral("KGB Archiver"), QCoreApplication::translate("Ops", "Cannot open the archive %1").arg(QFileInfo(out.path).fileName()) + QStringLiteral("\n\n") + Util::errorText(rc, QString::fromStdString(detail)));
            return Failed;
        }
        out.password = pw;
        out.locked = false;
        addRecent(out.path);
        return Opened;
    }
}

// The size of the archive is not known in advance: when the input is larger than the free space, ask before
// compressing for hours. false = do not start.
static bool confirmFreeSpace(QWidget *parent, const kgbeng::JobSpec &spec)
{
    quint64 total = 0;
    for (const std::string &in : spec.inputs) {
        QFileInfo fi(QFile::decodeName(in.c_str()));
        if (fi.isSymLink())
            continue;
        if (!fi.isDir()) {
            total += quint64(fi.size());
            continue;
        }
        QDirIterator it(fi.filePath(), QDir::Files | QDir::Hidden | QDir::System | QDir::NoSymLinks, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            total += quint64(it.fileInfo().size());
        }
    }
    QStorageInfo disk(QFileInfo(QFile::decodeName(spec.archive.c_str())).absolutePath());
    if (!disk.isValid() || disk.bytesAvailable() < 0 || total <= quint64(disk.bytesAvailable()))
        return true;
    const double GB = 1073741824.0;
    const QString text = QCoreApplication::translate("Ops",
        "The files take %1 GB, but only %2 GB are free on the destination disk. Games, films, pictures and archives hardly get any smaller, so the disk may fill up during the compression.\n\nContinue anyway?")
        .arg(total / GB, 0, 'f', 1).arg(disk.bytesAvailable() / GB, 0, 'f', 1);
    return QMessageBox::warning(parent, QStringLiteral("KGB Archiver"), text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

int create(QWidget *parent, const kgbeng::JobSpec &spec, bool autoClose, bool showAfter)
{
    if (!confirmFreeSpace(parent, spec))
        return kgbeng::ErrCancelled;
    ProgressDialog pd(spec, parent);
    pd.setAutoClose(autoClose);
    if (!pd.startJob()) {
        QMessageBox::warning(parent, QStringLiteral("KGB Archiver"), QCoreApplication::translate("Ops", "Another operation is running."));
        return kgbeng::ErrBadArgs;
    }
    pd.exec();
    int rc = pd.isFinished() ? pd.jobResult() : kgbeng::ErrCancelled;
    if (rc == 0) {
        addRecent(QString::fromStdString(spec.archive));
        if (showAfter)
            openInFileManager(QFileInfo(QString::fromStdString(spec.archive)).absolutePath());
    }
    return rc;
}

int extract(QWidget *parent, const OpenedArchive &a, const ExtractOptions &o, bool autoClose)
{
    // which files are going to be written, and which of them exist already
    QStringList targets;
    QStringList sel = o.selection;
    if (a.info.listAvailable) {
        for (const kgbeng::Entry &e : a.info.entries) {
            if (e.isDir)
                continue;
            QString p = QString::fromStdString(e.path);
            bool on = sel.isEmpty();
            for (const QString &s : sel)
                if (p == s || p.startsWith(s + QLatin1Char('/')))
                    on = true;
            if (on)
                targets << p;
        }
    }
    QStringList skip;
    int policy = o.overwrite;
    if (policy != ExtractOptions::All) {
        for (const kgbeng::Entry &e : a.info.entries) {
            if (policy == ExtractOptions::All)
                break;		// "yes to all" was chosen
            if (e.isDir)
                continue;
            QString p = QString::fromStdString(e.path);
            if (!targets.contains(p))
                continue;
            QFileInfo ex(QDir(o.destination).filePath(p));
            if (!ex.exists() && !ex.isSymLink())
                continue;
            if (policy == ExtractOptions::Never) {
                skip << p;
            } else {
                OverwriteDialog dlg(ex, e, parent);
                dlg.exec();
                switch (dlg.choice()) {
                case OverwriteDialog::YesToAll: policy = ExtractOptions::All; break;
                case OverwriteDialog::Yes: break;
                case OverwriteDialog::No: skip << p; break;
                case OverwriteDialog::NoToAll: skip << p; policy = ExtractOptions::Never; break;
                }
            }
        }
    }
    kgbeng::JobSpec spec;
    spec.kind = kgbeng::JobSpec::Extract;
    spec.archive = a.path.toStdString();
    spec.destDir = o.destination.toStdString();
    spec.password = (o.password.isEmpty() ? a.password : o.password).toStdString();
    if (!skip.isEmpty() || !sel.isEmpty()) {
        // the engine wants the files themselves (the directories of a selection are expanded here)
        for (const QString &p : targets)
            if (!skip.contains(p))
                spec.selection.push_back(p.toStdString());
        if (spec.selection.empty()) {
            QMessageBox::information(parent, QStringLiteral("KGB Archiver"), QCoreApplication::translate("Ops", "Nothing to extract: all the files exist already."));
            return 1;
        }
    }
    ProgressDialog pd(spec, parent);
    pd.setAutoClose(autoClose && !o.openDestination);
    if (!pd.startJob()) {
        QMessageBox::warning(parent, QStringLiteral("KGB Archiver"), QCoreApplication::translate("Ops", "Another operation is running."));
        return kgbeng::ErrBadArgs;
    }
    pd.exec();
    int rc = pd.isFinished() ? pd.jobResult() : kgbeng::ErrCancelled;
    if (rc == 0) {
        if (o.openDestination)
            openInFileManager(o.destination);
        if (o.deleteArchive && !QFile::moveToTrash(a.path))
            QMessageBox::warning(parent, QStringLiteral("KGB Archiver"), QCoreApplication::translate("Ops", "Cannot move the archive to the trash."));
    }
    return rc;
}

int test(QWidget *parent, const OpenedArchive &a, bool autoClose)
{
    QString pw = a.password;
    if (a.info.encrypted && pw.isEmpty()) {
        if (!PasswordDialog::ask(parent, QFileInfo(a.path).fileName(), pw))
            return kgbeng::ErrCancelled;
    }
    kgbeng::JobSpec spec;
    spec.kind = kgbeng::JobSpec::Test;
    spec.archive = a.path.toStdString();
    spec.password = pw.toStdString();
    ProgressDialog pd(spec, parent);
    pd.setAutoClose(autoClose);
    if (!pd.startJob()) {
        QMessageBox::warning(parent, QStringLiteral("KGB Archiver"), QCoreApplication::translate("Ops", "Another operation is running."));
        return kgbeng::ErrBadArgs;
    }
    pd.exec();
    return pd.isFinished() ? pd.jobResult() : kgbeng::ErrCancelled;
}

}	// namespace Ops
