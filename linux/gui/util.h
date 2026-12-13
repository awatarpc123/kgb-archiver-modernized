// util.h - small helpers shared by the windows of kgb-archiver: number and date formatting, names of the algorithms,
// error texts, settings.
#pragma once
#include <QCoreApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariant>
#include "engine.h"

#ifndef KGB_VERSION
#define KGB_VERSION "2.3.0"
#endif

namespace Util {

// "93.6MB" like the Windows program (units of 1024, one decimal)
QString formatSize(quint64 bytes);
// hh:mm:ss; unknown (negative) -> "--:--:--", more than 99999 hours -> ">99999:59:59"
QString formatDuration(qint64 seconds);
QString formatDate(const QDateTime &dt);
QString formatDateIso(const QDateTime &dt);
// the Windows style attribute string of an archive entry ("drwa--")
QString attributesWindows(uint32_t attrib, bool isDir);
// the Unix style string of a file ("drwxr-xr-x")
QString attributesUnix(const QFileInfo &fi);

QString algorithmName(int algorithm);					// "PAQ8 (very strong, slow)"
QString algorithmShortName(int algorithm);				// "PAQ8L"
QString levelName(int level);							// "Minimal" ... "Maximum"
QString errorText(int code, const QString &detail);

QString typeDescription(const QFileInfo &fi);
bool isArchiveName(const QString &name);				// .kgb and the other archive types of the "Archives" group
bool isKgbName(const QString &name);

QString nativeAbsolute(const QString &p);
QString uniqueName(const QString &dir, const QString &name);	// "name", "name (2)", ...

// the settings file (~/.config/kgb-archiver/kgb-archiver.conf, or $KGB_CONFIG_DIR/...)
QSettings &settings();
QString homeDir();

// Installs the translation of the program: pref = "system", "pl" or "en". Returns the language in use ("pl" or "en").
// A previously installed translation is replaced.
QString loadLanguage(const QString &pref);
QString currentLanguage();

}	// namespace Util
