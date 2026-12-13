#include "util.h"
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>
#include <QDir>
#include <QLocale>
#include <QMimeDatabase>
#include <QMimeType>
#include <QStandardPaths>
#include <cmath>


namespace Util {

QString formatSize(quint64 bytes)
{
    static const char *units[] = {"B", "KB", "MB", "GB", "TB", "PB", "EB", "ZB", "YB"};
    long double v = (long double)bytes;
    int i = 0;
    while (v >= 1024.0L && i < 8) {
        v /= 1024.0L;
        i++;
    }
    // as the Windows program: B without a decimal would look odd next to "1.5KB", so keep one decimal everywhere
    return QLocale().toString((double)v, 'f', 1) + QLatin1String(units[i]);
}

QString formatDuration(qint64 seconds)
{
    if (seconds < 0)
        return QStringLiteral("--:--:--");
    qint64 h = seconds / 3600;
    if (h > 99999)
        return QStringLiteral(">99999:59:59");
    return QString::asprintf("%02lld:%02d:%02d", (long long)h, (int)((seconds % 3600) / 60), (int)(seconds % 60));
}

QString formatDate(const QDateTime &dt)
{
    if (!dt.isValid())
        return QString();
    // four digit year, no seconds: "13.12.2026 14:05" in Polish, "2026-12-13 14:05" otherwise
    return dt.toString(currentLanguage() == QLatin1String("pl") ? QStringLiteral("dd.MM.yyyy HH:mm") : QStringLiteral("yyyy-MM-dd HH:mm"));
}

QString formatDateIso(const QDateTime &dt)
{
    return dt.isValid() ? dt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")) : QString();
}

QString attributesWindows(uint32_t a, bool isDir)
{
    QString s;
    s += (isDir || (a & kgbeng::AttrDirectory)) ? 'd' : '-';
    s += (a & kgbeng::AttrReadOnly) ? QStringLiteral("r-") : QStringLiteral("rw");
    s += (a & kgbeng::AttrArchive) ? 'a' : '-';
    s += (a & kgbeng::AttrHidden) ? 'h' : '-';
    s += (a & kgbeng::AttrSystem) ? 's' : '-';
    return s;
}

QString attributesUnix(const QFileInfo &fi)
{
    QString s;
    s += fi.isSymLink() ? 'l' : (fi.isDir() ? 'd' : '-');
    QFileDevice::Permissions p = fi.permissions();
    s += (p & QFileDevice::ReadOwner) ? 'r' : '-';
    s += (p & QFileDevice::WriteOwner) ? 'w' : '-';
    s += (p & QFileDevice::ExeOwner) ? 'x' : '-';
    s += (p & QFileDevice::ReadGroup) ? 'r' : '-';
    s += (p & QFileDevice::WriteGroup) ? 'w' : '-';
    s += (p & QFileDevice::ExeGroup) ? 'x' : '-';
    s += (p & QFileDevice::ReadOther) ? 'r' : '-';
    s += (p & QFileDevice::WriteOther) ? 'w' : '-';
    s += (p & QFileDevice::ExeOther) ? 'x' : '-';
    return s;
}

QString algorithmName(int a)
{
    switch (a) {
    case 0: return QCoreApplication::translate("Util", "No compression");
    case 1: return QStringLiteral("PAQ1");
    case 2: return QStringLiteral("PAQ2");
    case 3: return QStringLiteral("PAQ3");
    case 4: return QStringLiteral("PAQ4");
    case 5: return QStringLiteral("PAQ5");
    case 6: return QStringLiteral("PAQ6");
    case 7: return QStringLiteral("PAQ7");
    case 8: return QCoreApplication::translate("Util", "PAQ8 (very strong, slow)");
    case 9: return QCoreApplication::translate("Util", "ZSTD (very fast)");
    }
    return QCoreApplication::translate("Util", "Unknown algorithm");
}

QString algorithmShortName(int a)
{
    switch (a) {
    case 0: return QCoreApplication::translate("Util", "No compression");
    case 8: return QStringLiteral("PAQ8L");
    case 9: return QStringLiteral("Zstandard");
    default:
        return (a >= 1 && a <= 7) ? QStringLiteral("PAQ%1").arg(a) : QCoreApplication::translate("Util", "Unknown algorithm");
    }
}

QString levelName(int l)
{
    switch (l) {
    case 0: return QCoreApplication::translate("Util", "Minimal");
    case 1: return QCoreApplication::translate("Util", "Very weak");
    case 2: return QCoreApplication::translate("Util", "Weak");
    case 3: return QCoreApplication::translate("Util", "Normal");
    case 4: return QCoreApplication::translate("Util", "Medium");
    case 5: return QCoreApplication::translate("Util", "Above medium");
    case 6: return QCoreApplication::translate("Util", "Good");
    case 7: return QCoreApplication::translate("Util", "Very good");
    case 8: return QCoreApplication::translate("Util", "Extreme");
    case 9: return QCoreApplication::translate("Util", "Maximum");
    }
    return QString::number(l);
}

QString errorText(int code, const QString &detail)
{
    QString t;
    using namespace kgbeng;
    switch (code) {
    case ErrBroken: t = QCoreApplication::translate("Util", "The archive is damaged!"); break;
    case ErrWrongPassword: t = QCoreApplication::translate("Util", "The password is wrong!"); break;
    case ErrAuthFailed: t = QCoreApplication::translate("Util", "The archive is damaged or was modified (the authentication check failed)."); break;
    case ErrChecksum: t = QCoreApplication::translate("Util", "The archive is damaged (checksum mismatch)."); break;
    case ErrNoMemory: t = QCoreApplication::translate("Util", "Not enough memory. Use fewer threads or a smaller block size."); break;
    case ErrCancelled: t = QCoreApplication::translate("Util", "Aborted by the user!"); break;
    case ErrBlockModule: t = QCoreApplication::translate("Util", "The compression module is missing or incompatible."); break;
    case ErrUnsupported: t = QCoreApplication::translate("Util", "The archive was made by a newer KGB Archiver or uses unsupported parameters."); break;
    case ErrBadPath: t = QCoreApplication::translate("Util", "The archive contains an unsafe file path."); break;
    case ErrIo: t = QCoreApplication::translate("Util", "Read or write error."); break;
    case ErrIncomplete: t = QCoreApplication::translate("Util", "The archive is incomplete (the compression was interrupted)."); break;
    case ErrBadArgs: t = QCoreApplication::translate("Util", "Invalid parameters."); break;
    default:
        if (code > 0)
            t = QString::fromLocal8Bit(strerror(code));
        else
            t = QCoreApplication::translate("Util", "Undefined error, code ") + QString::number(code);
    }
    if (!detail.isEmpty() && code != ErrCancelled && code != ErrWrongPassword)
        t += QStringLiteral("\n") + detail;
    return t;
}

bool isKgbName(const QString &name)
{
    return name.endsWith(QLatin1String(".kgb"), Qt::CaseInsensitive);
}

bool isArchiveName(const QString &name)
{
    static const char *ext[] = {".kgb", ".zip", ".7z", ".rar", ".tar", ".gz", ".bz2", ".xz", ".zst", ".tgz", ".txz", ".deb", ".rpm", ".iso", ".cab", ".jar"};
    for (const char *e : ext)
        if (name.endsWith(QLatin1String(e), Qt::CaseInsensitive))
            return true;
    return false;
}

QString typeDescription(const QFileInfo &fi)
{
    if (fi.isDir())
        return QCoreApplication::translate("Util", "Directory");
    if (isKgbName(fi.fileName()))
        return QCoreApplication::translate("Util", "KGB archive");
    QMimeType mt = QMimeDatabase().mimeTypeForFile(fi, QMimeDatabase::MatchExtension);
    QString c = mt.comment();
    if (c.isEmpty() || mt.isDefault())
        c = fi.suffix().isEmpty() ? QCoreApplication::translate("Util", "File") : QCoreApplication::translate("Util", "%1 file").arg(fi.suffix().toUpper());
    return c;
}

QString nativeAbsolute(const QString &p)
{
    return QDir::cleanPath(QFileInfo(p).absoluteFilePath());
}

QString uniqueName(const QString &dir, const QString &name)
{
    QFileInfo fi(name);
    QString base = fi.completeBaseName(), suf = fi.suffix();
    QString cand = name;
    for (int i = 2; QFileInfo::exists(dir + QLatin1Char('/') + cand); ++i)
        cand = base + QStringLiteral(" (%1)").arg(i) + (suf.isEmpty() ? QString() : QLatin1Char('.') + suf);
    return cand;
}

QString homeDir()
{
    return QDir::homePath();
}

QSettings &settings()
{
    static QSettings *s = nullptr;
    if (!s) {
        QString dir = qEnvironmentVariable("KGB_CONFIG_DIR");
        if (dir.isEmpty())
            dir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/kgb-archiver");
        QDir().mkpath(dir);
        s = new QSettings(dir + QStringLiteral("/kgb-archiver.conf"), QSettings::IniFormat);
    }
    return *s;
}

static QString g_language = QStringLiteral("en");
static QTranslator *g_own = nullptr, *g_qt = nullptr;

QString currentLanguage()
{
    return g_language;
}

QString loadLanguage(const QString &prefIn)
{
    QString pref = prefIn.isEmpty() ? QStringLiteral("system") : prefIn;
    QString lang = QStringLiteral("en");
    if (pref == QLatin1String("pl") || pref == QLatin1String("en")) {
        lang = pref;
    } else {
        // the first preferred language of the system that we have
        const QStringList ui = QLocale::system().uiLanguages();
        for (const QString &l : ui) {
            if (l.startsWith(QLatin1String("pl"), Qt::CaseInsensitive)) {
                lang = QStringLiteral("pl");
                break;
            }
            if (l.startsWith(QLatin1String("en"), Qt::CaseInsensitive))
                break;
        }
    }
    if (g_own) {
        QCoreApplication::removeTranslator(g_own);
        delete g_own;
        g_own = nullptr;
    }
    if (g_qt) {
        QCoreApplication::removeTranslator(g_qt);
        delete g_qt;
        g_qt = nullptr;
    }
    g_own = new QTranslator;
    if (g_own->load(QStringLiteral(":/i18n/kgb-archiver_%1.qm").arg(lang)))
        QCoreApplication::installTranslator(g_own);
    else {
        delete g_own;
        g_own = nullptr;
    }
    // the texts of Qt itself (file dialog, standard buttons) when the system has them
    g_qt = new QTranslator;
    if (g_qt->load(QLocale(lang), QStringLiteral("qtbase"), QStringLiteral("_"), QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        QCoreApplication::installTranslator(g_qt);
    else {
        delete g_qt;
        g_qt = nullptr;
    }
    g_language = lang;
    QLocale::setDefault(QLocale(lang == QLatin1String("pl") ? QLocale::Polish : QLocale::English));
    return lang;
}

}	// namespace Util
