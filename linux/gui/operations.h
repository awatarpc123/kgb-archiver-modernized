// operations.h - the complete user flows built from the dialogs and the engine: opening an archive (password prompt),
// creating, extracting (overwrite policy, conflicts), testing. Used by the main window, by the command line modes
// (--compress, --extract-here, --extract-to) and by the tests.
#pragma once
#include <QString>
#include <QStringList>
#include "engine.h"
#include "extractdialog.h"

class QWidget;

namespace Ops {

struct OpenedArchive {
    QString path;
    kgbeng::ArchiveInfo info;
    QString password;
    bool locked = false;			// encrypted KGB3 archive whose file list could not be read (no password given)
};

enum OpenResult { Opened, Locked, Failed };

// Reads the archive. An encrypted KGB3 archive needs the password: it is asked for (unless "password" is given);
// when the user cancels, the result is Locked. Errors are reported with a message box when "report" is true.
OpenResult open(QWidget *parent, const QString &path, OpenedArchive &out, const QString &password = QString(), bool report = true);

// creates the archive in a progress window; returns the engine result (0 = ok)
int create(QWidget *parent, const kgbeng::JobSpec &spec, bool autoClose = false, bool showAfter = false);

// extracts into options.destination; asks about files that exist already according to options.overwrite.
// Returns the engine result, or 1 when there was nothing to do (all files skipped).
int extract(QWidget *parent, const OpenedArchive &archive, const ExtractOptions &options, bool autoClose = false);

// the progress window stays open after the test (the result is shown in it) unless autoClose is set and no error was found
int test(QWidget *parent, const OpenedArchive &archive, bool autoClose = false);

// remembers an archive in the list of recent archives (limited by the option)
void addRecent(const QString &path);
QStringList recentArchives();
void openInFileManager(const QString &path);

}	// namespace Ops
