// kgb-archiver - graphical interface of KGB Archiver 2 (Qt 6 Widgets).
//
//   kgb-archiver [archive.kgb | directory]
//   kgb-archiver --compress file...        "New archive" window for the given files
//   kgb-archiver --extract-here archive    extract next to the archive (asks about files that exist)
//   kgb-archiver --extract-to archive      "Extract" window
//   kgb-archiver --kgb-screenshots dir     (test harness, needs QT_QPA_PLATFORM=offscreen)
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QMessageBox>
#include <QTimer>
#include <stdio.h>
#include <string.h>
#include "extractdialog.h"
#include "mainwindow.h"
#include "newarchivedialog.h"
#include "operations.h"
#include "screenshots.h"
#include "theme.h"
#include "util.h"

static void usage(FILE *f)
{
    fputs("Usage: kgb-archiver [options] [archive.kgb | directory]\n"
          "  kgb-archiver                          open the file manager\n"
          "  kgb-archiver ARCHIVE.kgb              open the archive\n"
          "  kgb-archiver --compress FILE...       New archive window for the files\n"
          "  kgb-archiver --extract-here ARCHIVE   extract next to the archive\n"
          "  kgb-archiver --extract-to ARCHIVE     Extract window\n"
          "Options:\n"
          "  --lang pl|en        language of the interface (default: from the settings / the system)\n"
          "  --theme light|dark  colour scheme (default: from the settings / the system)\n"
          "  --version           print the version\n"
          "  --help              print this text\n"
          "Environment: KGB_THEME=light|dark, KGB_CONFIG_DIR=directory of the settings file.\n",
          f);
}

int main(int argc, char **argv)
{
    // options that need no display
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--version") || !strcmp(argv[i], "-V")) {
            printf("kgb-archiver %s\n", KGB_VERSION);
            return 0;
        }
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            usage(stdout);
            return 0;
        }
    }

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("kgb-archiver"));
    QApplication::setApplicationDisplayName(QStringLiteral("KGB Archiver"));
    QApplication::setApplicationVersion(QStringLiteral(KGB_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("kgb-archiver"));
    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("kgb-archiver"), QIcon(QStringLiteral(":/icons/hicolor/128x128/apps/kgb-archiver.png"))));

    enum { Open, Compress, ExtractHere, ExtractTo, Screenshots } mode = Open;
    QString lang, theme, outDir;
    QStringList rest;
    const QStringList args = QCoreApplication::arguments().mid(1);
    for (int i = 0; i < args.size(); i++) {
        const QString &a = args[i];
        if (a == QLatin1String("--compress"))
            mode = Compress;
        else if (a == QLatin1String("--extract-here"))
            mode = ExtractHere;
        else if (a == QLatin1String("--extract-to"))
            mode = ExtractTo;
        else if (a == QLatin1String("--kgb-screenshots")) {
            mode = Screenshots;
            if (i + 1 < args.size())
                outDir = args[++i];
        } else if (a == QLatin1String("--lang") && i + 1 < args.size())
            lang = args[++i];
        else if (a == QLatin1String("--theme") && i + 1 < args.size())
            theme = args[++i];
        else if (a.startsWith(QLatin1String("--")) && a.size() > 2) {
            fprintf(stderr, "kgb-archiver: unknown option %s\n", qPrintable(a));
            usage(stderr);
            return 2;
        } else
            rest << a;
    }

    if (mode == Screenshots) {
        if (QGuiApplication::platformName() != QLatin1String("offscreen")) {
            fprintf(stderr, "kgb-archiver: --kgb-screenshots works only with QT_QPA_PLATFORM=offscreen (no window may appear on the screen)\n");
            return 2;
        }
        if (outDir.isEmpty()) {
            fprintf(stderr, "kgb-archiver: --kgb-screenshots needs a directory\n");
            return 2;
        }
        return Screenshots::run(outDir);
    }

    QSettings &st = Util::settings();
    Util::loadLanguage(lang.isEmpty() ? st.value(QStringLiteral("General/language"), QStringLiteral("system")).toString() : lang);
    Theme::instance().setMode(Theme::modeFromString(theme.isEmpty() ? st.value(QStringLiteral("General/theme"), QStringLiteral("system")).toString() : theme));

    // paths given relative to the directory where the program was started
    for (QString &p : rest)
        p = QFileInfo(p).absoluteFilePath();

    if (mode == Compress) {
        if (rest.isEmpty()) {
            fprintf(stderr, "kgb-archiver: --compress needs at least one file or directory\n");
            return 2;
        }
        NewArchiveDialog dlg(rest, NewArchiveDialog::suggestedArchive(rest));
        if (dlg.exec() != QDialog::Accepted)
            return 1;
        int rc = Ops::create(nullptr, dlg.spec(), false, dlg.showAfter());
        return rc == 0 ? 0 : 1;
    }
    if (mode == ExtractHere || mode == ExtractTo) {
        if (rest.size() != 1) {
            fprintf(stderr, "kgb-archiver: %s needs one archive\n", mode == ExtractHere ? "--extract-here" : "--extract-to");
            return 2;
        }
        Ops::OpenedArchive a;
        if (Ops::open(nullptr, rest[0], a) != Ops::Opened)
            return 1;
        ExtractOptions o;
        if (mode == ExtractTo) {
            ExtractDialog dlg(a.path, a.info, a.password);
            if (dlg.exec() != QDialog::Accepted)
                return 1;
            o = dlg.options();
        } else {
            o.destination = QFileInfo(a.path).absolutePath();
            o.overwrite = ExtractOptions::Ask;
            o.password = a.password;
        }
        int rc = Ops::extract(nullptr, a, o, mode == ExtractHere);
        return rc == 0 ? 0 : 1;
    }

    MainWindow w;
    w.show();
    if (!rest.isEmpty()) {
        QString p = rest[0];
        QTimer::singleShot(0, &w, [&w, p]() { w.openPath(p); });
    } else {
        QTimer::singleShot(0, &w, [&w]() {
            QString last = Util::settings().value(QStringLiteral("FileManager/lastDirectory")).toString();
            w.showDirectory(QFileInfo(last).isDir() ? last : QDir::homePath());
        });
    }
    return app.exec();
}
