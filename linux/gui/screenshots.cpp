#include "screenshots.h"
#include "dialogs.h"
#include "engine.h"
#include "extractdialog.h"
#include "mainwindow.h"
#include "newarchivedialog.h"
#include "operations.h"
#include "optionsdialog.h"
#include "progressdialog.h"
#include "theme.h"
#include "util.h"
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QMenu>
#include <QPointer>
#include <QMessageBox>
#include <QSet>
#include <QTabWidget>
#include <QTextStream>
#include <QTimer>
#include <QDateTime>
#include <functional>
#include <utime.h>

namespace {

struct Ctx {
    QString out;
    QString prefix;
    QStringList log;
    int written = 0;
    int bad = 0;
    bool dark = false;
    QString home, archive, secret, legacy;
};

Ctx *g = nullptr;

void settle()
{
    for (int i = 0; i < 4; i++)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
}

// writes the picture of a widget; checks that it is not blank (one colour) and that the colour scheme is right
void snap(QWidget *w, const QString &name, bool checkScheme = false)
{
    w->ensurePolished();
    if (!w->isVisible())
        w->show();
    settle();
    QPixmap pm = w->grab();
    QImage img = pm.toImage().convertToFormat(QImage::Format_ARGB32);
    QString file = g->prefix + name + QStringLiteral(".png");
    bool saved = img.save(g->out + QLatin1Char('/') + file, "PNG");
    QSet<QRgb> colours;
    double lum = 0;
    qint64 n = 0;
    for (int y = 0; y < img.height(); y += 2)
        for (int x = 0; x < img.width(); x += 2) {
            QRgb c = img.pixel(x, y);
            if (colours.size() < 16)
                colours.insert(c);
            lum += qGray(c);
            n++;
        }
    lum = n ? lum / n : 0;
    QString status = QStringLiteral("ok");
    if (!saved || img.isNull() || img.width() < 20 || img.height() < 20) {
        status = QStringLiteral("FAILED (not saved or too small)");
        g->bad++;
    } else if (colours.size() <= 2) {
        status = QStringLiteral("FAILED (blank image)");
        g->bad++;
    } else if (checkScheme && ((g->dark && lum > 140) || (!g->dark && lum < 110))) {
        status = QStringLiteral("FAILED (the colours do not match the %1 scheme)").arg(g->dark ? QStringLiteral("dark") : QStringLiteral("light"));
        g->bad++;
    }
    g->written++;
    g->log << QStringLiteral("%1  %2x%3  colours>=%4  brightness=%5  %6").arg(file).arg(img.width()).arg(img.height()).arg(colours.size()).arg((int)lum).arg(status);
}

void snapAndDelete(QWidget *w, const QString &name, bool checkScheme = true)
{
    snap(w, name, checkScheme);
    w->hide();
    delete w;
    settle();
}

// runs "blocking" (a function that opens a modal dialog with exec()), takes a picture of the modal window and closes it
void snapModal(const QString &name, const std::function<void()> &blocking)
{
    auto tries = std::make_shared<int>(0);
    auto fn = std::make_shared<std::function<void()>>();
    *fn = [name, tries, fn]() {
        QWidget *m = QApplication::activeModalWidget();
        if (!m) {
            if (++*tries < 60)
                QTimer::singleShot(100, *fn);
            return;
        }
        g->log << QStringLiteral("  (modal window for %1: %2)").arg(name, QString::fromLatin1(m->metaObject()->className()));
        snap(m, name, true);
        if (QDialog *d = qobject_cast<QDialog *>(m))
            d->done(0);
        else
            m->close();
    };
    QTimer::singleShot(150, *fn);
    blocking();
}

void snapMenu(QMenu *m, QWidget *anchor, const QString &name)
{
    m->ensurePolished();
    m->popup(anchor->mapToGlobal(QPoint(40, 30)));
    settle();
    snap(m, name, true);
    m->hide();
    settle();
}

void touch(const QString &path, int daysAgo)
{
    struct utimbuf t;
    t.actime = t.modtime = QDateTime::currentSecsSinceEpoch() - qint64(daysAgo) * 86400 - 3600 * (daysAgo % 7);
    utime(QFile::encodeName(path).constData(), &t);
}

void write(const QString &path, const QByteArray &data, int daysAgo)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(data);
        f.close();
    }
    touch(path, daysAgo);
}

QByteArray text(int lines)
{
    QByteArray b;
    for (int i = 0; i < lines; i++)
        b += "KGB Archiver sample line " + QByteArray::number(i) + " - the quick brown fox jumps over the lazy dog\n";
    return b;
}

bool makeArchive(const QString &archive, const QStringList &inputs, int algorithm, int mode, bool compat, const QString &password)
{
    kgbeng::JobSpec s;
    s.kind = kgbeng::JobSpec::Create;
    s.archive = archive.toStdString();
    for (const QString &i : inputs)
        s.inputs.push_back(i.toStdString());
    s.algorithm = algorithm;
    s.mode = mode;
    s.compat = compat;
    s.threads = 1;
    s.password = password.toStdString();
    kgbeng::Job job(s);
    if (!job.start())
        return false;
    job.wait();
    return job.progress().result == 0;
}

void sampleData(const QString &home)
{
    write(home + "/Documents/report-2026.txt", text(400), 3);
    write(home + "/Documents/notes.md", text(40), 9);
    write(home + "/Documents/budget.csv", text(120), 20);
    write(home + "/Documents/Letters/to-the-bank.txt", text(15), 30);
    write(home + "/Pictures/holiday.png", QByteArray(48000, 'x'), 40);
    write(home + "/Pictures/logo.svg", "<svg xmlns='http://www.w3.org/2000/svg'/>", 41);
    write(home + "/Music/song.mp3", QByteArray(210000, 'm'), 60);
    write(home + "/Videos/clip.mp4", QByteArray(480000, 'v'), 61);
    write(home + "/Projects/kgb/main.cpp", text(90), 2);
    write(home + "/Projects/kgb/Makefile", text(10), 2);
    write(home + "/Downloads/backup-2025.tar.gz", QByteArray(150000, 'z'), 120);
    write(home + "/Downloads/readme.txt", text(8), 1);
    write(home + "/script.sh", "#!/bin/sh\necho hello\n", 5);
    QFile::setPermissions(home + "/script.sh", QFile::permissions(home + "/script.sh") | QFileDevice::ExeOwner);
    QDir().mkpath(home + "/Desktop");
}

}	// namespace

namespace Screenshots {

int run(const QString &outDirIn)
{
    // a fixed name, so that the pictures do not show a random directory name
    struct Work {
        QString path = QDir::tempPath() + QStringLiteral("/kgb-demo");
        Work() { QDir(path).removeRecursively(); QDir().mkpath(path); }
        ~Work() { QDir(path).removeRecursively(); }
    } tmp;
    QString outDir = QDir(outDirIn).absolutePath();
    QDir().mkpath(outDir);
    qputenv("KGB_CONFIG_DIR", (tmp.path + QStringLiteral("/config")).toUtf8());
    qputenv("HOME", (tmp.path + QStringLiteral("/home")).toUtf8());
    QString home = tmp.path + QStringLiteral("/home/anna");
    sampleData(home);
    QString arch = home + QStringLiteral("/Documents-backup.kgb");
    QString secret = home + QStringLiteral("/private.kgb");
    QString legacy = home + QStringLiteral("/old-format.kgb");
    // KGB3 (PAQ7), KGB3 with a password, and the old format (KGB2, PAQ3)
    bool madeAll = makeArchive(arch, {home + "/Documents", home + "/Projects"}, 7, 1, false, QString());
    madeAll = makeArchive(secret, {home + "/Pictures"}, 7, 0, false, QStringLiteral("demo")) && madeAll;
    madeAll = makeArchive(legacy, {home + "/Documents/notes.md", home + "/Downloads/readme.txt"}, 3, 2, false, QString()) && madeAll;

    Ctx ctx;
    ctx.out = outDir;
    ctx.home = home;
    ctx.archive = arch;
    ctx.secret = secret;
    ctx.legacy = legacy;
    g = &ctx;
    ctx.log << QStringLiteral("kgb-archiver %1 screenshot harness, platform %2").arg(QStringLiteral(KGB_VERSION), QGuiApplication::platformName());
    ctx.log << QStringLiteral("sample archives created: %1").arg(madeAll ? QStringLiteral("yes") : QStringLiteral("NO (error)"));
    if (!madeAll)
        ctx.bad++;

    QElapsedTimer clock;
    clock.start();
    // a window nobody takes care of must not block the harness for ever
    QTimer watchdog;
    QPointer<QWidget> lastModal;
    QObject::connect(&watchdog, &QTimer::timeout, [&]() {
        QWidget *m = QApplication::activeModalWidget();
        if (m && m == lastModal) {
            g->log << QStringLiteral("watchdog: closed an unexpected modal window (%1)").arg(QString::fromLatin1(m->metaObject()->className()));
            g->bad++;
            if (QDialog *d = qobject_cast<QDialog *>(m))
                d->done(0);
            else
                m->close();
        }
        lastModal = m;
    });
    watchdog.start(3000);
    const QStringList langs = {QStringLiteral("en"), QStringLiteral("pl")};
    const QStringList themes = {QStringLiteral("light"), QStringLiteral("dark")};
    for (const QString &lang : langs) {
        for (const QString &th : themes) {
            ctx.prefix = lang + QLatin1Char('-') + th + QLatin1Char('-');
            ctx.dark = th == QLatin1String("dark");
            ctx.log << QString();
            ctx.log << QStringLiteral("== language %1, scheme %2 ==").arg(lang, th);
            Util::settings().setValue(QStringLiteral("General/language"), lang);
            Util::loadLanguage(lang);
            Theme::instance().setMode(ctx.dark ? Theme::Dark : Theme::Light);
            Util::settings().setValue(QStringLiteral("General/saveLayout"), false);
            Util::settings().setValue(QStringLiteral("NewArchive/algorithm"), 7);

            // ---- the main window ----
            {
                MainWindow *w = new MainWindow;
                w->resize(1000, 640);
                w->show();
                settle();
                w->showDirectory(home);
                settle();
                // select a file
                FileList *fl = w->fileList();
                for (int i = 0; i < fl->topLevelItemCount(); i++) {
                    QTreeWidgetItem *t = fl->topLevelItem(i);
                    for (int j = 0; j < t->childCount(); j++)
                        if (t->child(j)->text(0) == QLatin1String("Documents-backup.kgb"))
                            t->child(j)->setSelected(true);
                }
                settle();
                snap(w, QStringLiteral("main-files"), true);
                snapMenu(w->menu(0), w, QStringLiteral("menu-file"));
                snapMenu(w->menu(1), w, QStringLiteral("menu-edit"));
                snapMenu(w->menu(2), w, QStringLiteral("menu-view"));
                snapMenu(w->menu(3), w, QStringLiteral("menu-tools"));
                snapMenu(w->menu(4), w, QStringLiteral("menu-help"));
                QMenu *cm = w->createContextMenu();
                snapMenu(cm, w, QStringLiteral("menu-context-archive"));
                delete cm;

                w->showDirectory(home + QStringLiteral("/Documents"));
                settle();
                for (int i = 0; i < fl->topLevelItemCount(); i++) {
                    QTreeWidgetItem *t = fl->topLevelItem(i);
                    for (int j = 0; j < t->childCount() && j < 2; j++)
                        if (t->child(j)->text(0) != QLatin1String(".."))
                            t->child(j)->setSelected(true);
                }
                settle();
                cm = w->createContextMenu();
                snapMenu(cm, w, QStringLiteral("menu-context-files"));
                delete cm;
                snap(w, QStringLiteral("main-documents"), true);

                w->openArchive(arch);
                settle();
                snap(w, QStringLiteral("main-archive"), true);
                for (int i = 0; i < fl->topLevelItemCount(); i++) {
                    QTreeWidgetItem *t = fl->topLevelItem(i);
                    for (int j = 0; j < t->childCount(); j++)
                        if (fl->rowOf(t->child(j)).isDir && !fl->rowOf(t->child(j)).isUp) {
                            t->child(j)->setSelected(true);
                            break;
                        }
                }
                settle();
                cm = w->createContextMenu();
                snapMenu(cm, w, QStringLiteral("menu-context-in-archive"));
                delete cm;

                w->openArchive(legacy);
                settle();
                snap(w, QStringLiteral("main-archive-kgb2"), true);

                // an encrypted archive: the password prompt, then the content
                snapModal(QStringLiteral("dialog-password"), [&]() { w->openArchive(secret); });
                settle();
                snap(w, QStringLiteral("main-archive-locked"), true);
                w->openArchive(secret, QStringLiteral("demo"));
                settle();
                snap(w, QStringLiteral("main-archive-encrypted"), true);

                // column chooser, information, properties, options, about
                w->showDirectory(home);
                settle();
                ColumnsDialog *cd = new ColumnsDialog(w->fileList()->columnsVisible(), w);
                snapAndDelete(cd, QStringLiteral("dialog-columns"));
                kgbeng::ArchiveInfo info;
                std::string detail;
                if (kgbeng::openArchive(arch.toStdString(), "", info, detail) == 0) {
                    snapAndDelete(new InformationDialog(arch, info, w), QStringLiteral("dialog-information"));
                    if (!info.entries.empty()) {
                        for (const kgbeng::Entry &e : info.entries)
                            if (!e.isDir) {
                                snapAndDelete(new PropertiesDialog(e, w), QStringLiteral("dialog-properties-entry"));
                                break;
                            }
                    }
                    ExtractDialog *ed = new ExtractDialog(arch, info, QString(), QStringList(), w);
                    ed->setDestination(home + QStringLiteral("/extracted"));
                    snap(ed, QStringLiteral("dialog-extract-main"), true);
                    ed->setCurrentTab(1);
                    snap(ed, QStringLiteral("dialog-extract-files"), true);
                    ed->hide();
                    delete ed;
                }
                snapAndDelete(new PropertiesDialog(QFileInfo(home + QStringLiteral("/Documents/report-2026.txt")), w), QStringLiteral("dialog-properties-file"));
                OptionsDialog *od = new OptionsDialog(w);
                snap(od, QStringLiteral("dialog-options-main"), true);
                od->setCurrentTab(1);
                snap(od, QStringLiteral("dialog-options-filemanager"), true);
                od->setCurrentTab(2);
                snap(od, QStringLiteral("dialog-options-integration"), true);
                od->hide();
                delete od;
                AboutDialog *ab = new AboutDialog(w);
                snap(ab, QStringLiteral("dialog-about"), true);
                if (QTabWidget *tw = ab->findChild<QTabWidget *>()) {
                    tw->setCurrentIndex(tw->count() - 1);
                    snap(ab, QStringLiteral("dialog-about-licence"), true);
                }
                ab->hide();
                delete ab;
                {
                    QFileInfo ex(home + QStringLiteral("/Documents/notes.md"));
                    kgbeng::Entry in;
                    in.path = "Documents/notes.md";
                    in.size = 4096;
                    in.mtime = QDateTime::currentSecsSinceEpoch() - 86400 * 400;
                    OverwriteDialog *ow = new OverwriteDialog(ex, in, w);
                    snapAndDelete(ow, QStringLiteral("dialog-overwrite"));
                }
                // confirmation of the deletion (a message box)
                w->showDirectory(home + QStringLiteral("/Downloads"));
                settle();
                for (int i = 0; i < fl->topLevelItemCount(); i++) {
                    QTreeWidgetItem *t = fl->topLevelItem(i);
                    for (int j = 0; j < t->childCount(); j++)
                        if (t->child(j)->text(0) == QLatin1String("readme.txt"))
                            t->child(j)->setSelected(true);
                }
                settle();
                Util::settings().setValue(QStringLiteral("FileManager/confirmDelete"), true);
                snapModal(QStringLiteral("dialog-confirm-delete"), [&]() { w->deleteSelection(); });
                // extraction over existing files: the overwrite prompt through the real flow
                {
                    Ops::OpenedArchive oa;
                    if (Ops::open(w, arch, oa) == Ops::Opened) {
                        ExtractOptions o;
                        o.destination = home + QStringLiteral("/Downloads/unpacked");
                        o.overwrite = ExtractOptions::Ask;
                        QDir(o.destination).removeRecursively();
                        QDir().mkpath(o.destination + QStringLiteral("/Documents"));
                        write(o.destination + QStringLiteral("/Documents/notes.md"), text(3), 700);
                        snapModal(QStringLiteral("dialog-overwrite-flow"), [&]() { Ops::extract(w, oa, o, true); });
                    }
                }
                w->close();
                delete w;
                settle();
            }

            // ---- New archive ----
            {
                NewArchiveDialog *n = new NewArchiveDialog({home + QStringLiteral("/Documents"), home + QStringLiteral("/Pictures/holiday.png")}, home + QStringLiteral("/Documents.kgb"));
                n->resize(n->sizeHint().expandedTo(QSize(620, 520)));
                n->setAlgorithm(7);
                n->setLevel(3);
                snap(n, QStringLiteral("dialog-new-main"), true);
                n->setPassword(QStringLiteral("secret"), QStringLiteral("secret"));
                n->setCompat(true);
                snap(n, QStringLiteral("dialog-new-main-kgb2-password"), true);
                n->setCompat(false);
                n->setAlgorithm(9);
                n->setPassword(QString(), QString());
                snap(n, QStringLiteral("dialog-new-main-zstd"), true);
                n->setAlgorithm(8);
                n->setCurrentTab(1);
                snap(n, QStringLiteral("dialog-new-advanced"), true);
                n->setCurrentTab(2);
                snap(n, QStringLiteral("dialog-new-files"), true);
                n->hide();
                delete n;
            }

            // ---- progress ----
            {
                kgbeng::JobSpec s;
                s.kind = kgbeng::JobSpec::Create;
                s.archive = (home + QStringLiteral("/Documents.kgb")).toStdString();
                s.algorithm = 7;
                s.mode = 3;
                kgbeng::Progress p;
                p.totalBytes = 734003200;
                p.doneBytes = 301989888;
                p.fileSize = 52428800;
                p.fileDone = 18874368;
                p.compressedBytes = 98566144;
                p.currentFile = "Documents/Letters/to-the-bank.txt";
                p.threads = 2;
                p.blockMiB = 16;
                p.elapsed = 187.5;
                ProgressDialog *pd = new ProgressDialog(s);
                pd->showDemo(p, false, 0);
                snap(pd, QStringLiteral("dialog-progress-running"), true);
                p.doneBytes = p.totalBytes;
                p.fileDone = p.fileSize;
                p.compressedBytes = 211000000;
                pd->showDemo(p, true, 0);
                snap(pd, QStringLiteral("dialog-progress-done"), true);
                pd->showDemo(p, true, kgbeng::ErrCancelled);
                snap(pd, QStringLiteral("dialog-progress-cancelled"), true);
                p.detail = "The password is wrong or the archive is damaged.";
                pd->showDemo(p, true, kgbeng::ErrWrongPassword);
                snap(pd, QStringLiteral("dialog-progress-error"), true);
                p.elapsed = 400000000;
                p.totalBytes = 0;
                p.doneBytes = 0;
                pd->showDemo(p, false, 0);
                snap(pd, QStringLiteral("dialog-progress-huge-time"), true);
                pd->hide();
                delete pd;
            }
            settle();
        }
    }

    ctx.log << QString();
    ctx.log << QStringLiteral("images: %1, problems: %2, time: %3 s").arg(ctx.written).arg(ctx.bad).arg(clock.elapsed() / 1000);
    QFile lf(outDir + QStringLiteral("/screenshots.log"));
    if (lf.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream ts(&lf);
        for (const QString &l : ctx.log)
            ts << l << "\n";
    }
    for (const QString &l : ctx.log)
        if (l.contains(QLatin1String("FAILED")) || l.startsWith(QLatin1String("images:")) || l.contains(QLatin1String("created:")))
            printf("%s\n", qPrintable(l));
    return ctx.bad ? 1 : 0;
}

}	// namespace Screenshots
