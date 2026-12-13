// theme.h - light / dark look of the program (Fusion style + own palette and style sheet, accent blue like the
// refreshed Windows version), the icon loader (own SVG icons recoloured for the theme) and the detection of the system
// colour scheme.
#pragma once
#include <QColor>
#include <QDBusVariant>
#include <QHash>
#include <QIcon>
#include <QMimeType>
#include <QObject>
#include <QPixmap>

class Theme : public QObject {
    Q_OBJECT
public:
    enum Mode { System = 0, Light = 1, Dark = 2 };
    static Theme &instance();

    Mode mode() const { return m_mode; }
    // Light / Dark / System, as the user chose; the environment variable KGB_THEME=light|dark overrides it
    void setMode(Mode m);
    bool isDark() const { return m_dark; }
    // installs style, palette and style sheet for the current mode
    void apply();

    QColor accent() const;
    QColor mutedText() const;
    QColor textColor() const;

    // own SVG icon (":/icons/ui/<name>.svg") in the colours of the theme
    QIcon icon(const QString &name);
    QPixmap pixmap(const QString &name, int size, bool disabled = false);
    // icon of a file: the icon theme of the desktop when it has one, else the built in fallbacks
    QIcon fileIcon(const QMimeType &mt, bool isDir, bool isArchive);
    QIcon folderIcon(bool up = false);

    static bool systemPrefersDark();
    static Mode modeFromString(const QString &s);
    static QString modeToString(Mode m);

signals:
    void changed();

private slots:
    void onPortalChanged(const QString &ns, const QString &key, const QDBusVariant &value);

private:
    Theme();
    bool computeDark() const;
    QByteArray tinted(const QString &name, const QColor &c) const;

    Mode m_mode = System;
    bool m_dark = false;
    QHash<QString, QIcon> m_icons;
};
