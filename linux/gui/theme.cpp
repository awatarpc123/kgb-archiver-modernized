#include "theme.h"
#include "util.h"
#include <QApplication>
#include <QBuffer>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QMimeDatabase>
#include <QPainter>
#include <QPalette>
#include <QSvgRenderer>
#include <QStyleFactory>

Theme &Theme::instance()
{
    static Theme t;
    return t;
}

Theme::Theme()
{
    // remember what the system palette looked like before we replace it (last resort of the dark mode detection)
    if (qApp)
        qApp->setProperty("kgbSystemDark", QGuiApplication::palette().color(QPalette::Window).lightness() < 128);
}

Theme::Mode Theme::modeFromString(const QString &s)
{
    if (s.compare(QLatin1String("light"), Qt::CaseInsensitive) == 0)
        return Light;
    if (s.compare(QLatin1String("dark"), Qt::CaseInsensitive) == 0)
        return Dark;
    return System;
}

QString Theme::modeToString(Mode m)
{
    return m == Light ? QStringLiteral("light") : (m == Dark ? QStringLiteral("dark") : QStringLiteral("system"));
}

static int readPortalScheme()
{
    // org.freedesktop.portal.Settings.Read("org.freedesktop.appearance", "color-scheme"): 0 none, 1 dark, 2 light
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return -1;
    QDBusInterface iface(QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
                         QStringLiteral("org.freedesktop.portal.Settings"), bus);
    if (!iface.isValid())
        return -1;
    iface.setTimeout(400);
    QDBusMessage r = iface.call(QStringLiteral("Read"), QStringLiteral("org.freedesktop.appearance"), QStringLiteral("color-scheme"));
    if (r.type() != QDBusMessage::ReplyMessage || r.arguments().isEmpty())
        return -1;
    QVariant v = r.arguments().at(0);
    for (int i = 0; i < 3; i++) {
        if (v.canConvert<QDBusVariant>())
            v = v.value<QDBusVariant>().variant();
    }
    bool ok = false;
    int n = v.toInt(&ok);
    return ok ? n : -1;
}

bool Theme::systemPrefersDark()
{
    int p = readPortalScheme();
    if (p == 1)
        return true;
    if (p == 2)
        return false;
    QByteArray gtk = qgetenv("GTK_THEME");
    if (!gtk.isEmpty())
        return gtk.toLower().contains("dark");
    // KDE Plasma: ~/.config/kdeglobals [General] ColorScheme=BreezeDark
    QSettings kde(QDir::homePath() + QStringLiteral("/.config/kdeglobals"), QSettings::IniFormat);
    QString scheme = kde.value(QStringLiteral("General/ColorScheme")).toString();
    if (!scheme.isEmpty())
        return scheme.contains(QLatin1String("dark"), Qt::CaseInsensitive);
    return qApp && qApp->property("kgbSystemDark").toBool();
}

bool Theme::computeDark() const
{
    QString env = qEnvironmentVariable("KGB_THEME");
    if (!env.isEmpty()) {
        Mode e = modeFromString(env);
        if (e == Light)
            return false;
        if (e == Dark)
            return true;
    }
    if (m_mode == Light)
        return false;
    if (m_mode == Dark)
        return true;
    return systemPrefersDark();
}

void Theme::setMode(Mode m)
{
    m_mode = m;
    static bool connected = false;
    if (!connected) {
        connected = true;
        QDBusConnection::sessionBus().connect(QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
                                              QStringLiteral("org.freedesktop.portal.Settings"), QStringLiteral("SettingChanged"), this,
                                              SLOT(onPortalChanged(QString, QString, QDBusVariant)));
    }
    apply();
}

void Theme::onPortalChanged(const QString &ns, const QString &key, const QDBusVariant &)
{
    if (m_mode == System && ns == QLatin1String("org.freedesktop.appearance") && key == QLatin1String("color-scheme")) {
        bool d = computeDark();
        if (d != m_dark)
            apply();
    }
}

QColor Theme::accent() const { return m_dark ? QColor(0x3a, 0x8e, 0xe6) : QColor(0x00, 0x67, 0xc0); }
QColor Theme::mutedText() const { return m_dark ? QColor(0x9d, 0x9d, 0x9d) : QColor(0x6b, 0x6b, 0x6b); }
QColor Theme::textColor() const { return m_dark ? QColor(0xff, 0xff, 0xff) : QColor(0x1b, 0x1b, 0x1b); }

static QString qss(bool dark)
{
    const QString arrowDown = dark ? QStringLiteral(":/icons/qss/chevron-down-dark.svg") : QStringLiteral(":/icons/qss/chevron-down-light.svg");
    const QString arrowUp = dark ? QStringLiteral(":/icons/qss/chevron-up-dark.svg") : QStringLiteral(":/icons/qss/chevron-up-light.svg");
    struct { const char *k; const char *light; const char *dark; } colors[] = {
        {"@bg@", "#f3f3f3", "#202020"},
        {"@card@", "#ffffff", "#2b2b2b"},
        {"@base@", "#ffffff", "#272727"},
        {"@text@", "#1b1b1b", "#ffffff"},
        {"@muted@", "#6b6b6b", "#9d9d9d"},
        {"@border@", "#e0e0e0", "#3d3d3d"},
        {"@borderStrong@", "#c9c9c9", "#4a4a4a"},
        {"@button@", "#fbfbfb", "#333333"},
        {"@hover@", "#ececec", "#383838"},
        {"@pressed@", "#e2e2e2", "#2a2a2a"},
        {"@accent@", "#0067c0", "#3a8ee6"},
        {"@sel@", "#cce8ff", "#1c4a7d"},
        {"@selBorder@", "#99d1ff", "#2f77c4"},
        {"@scroll@", "#c1c1c1", "#5a5a5a"},
        {"@track@", "#e4e4e4", "#3c3c3c"},
    };
    QString s = QStringLiteral(R"(
QToolTip { background: @card@; color: @text@; border: 1px solid @borderStrong@; padding: 4px 6px; }
QMenuBar { background: transparent; padding: 2px 6px; }
QMenuBar::item { padding: 5px 12px; background: transparent; border-radius: 4px; }
QMenuBar::item:selected { background: @hover@; }
QMenuBar::item:pressed { background: @pressed@; }
QMenu { background: @card@; border: 1px solid @borderStrong@; border-radius: 8px; padding: 5px; }
QMenu::item { padding: 6px 26px 6px 12px; margin: 1px 2px; border-radius: 4px; }
QMenu::item:selected { background: @hover@; color: @text@; }
QMenu::item:disabled { color: @muted@; background: transparent; }
QMenu::icon { padding-left: 8px; }
QMenu::separator { height: 1px; background: @border@; margin: 4px 8px; }
QMenu::indicator { width: 14px; height: 14px; left: 8px; }
QMenu::indicator:checked { image: url(@checkText@); }

QGroupBox { background: @card@; border: 1px solid @border@; border-radius: 8px; margin: 0; padding: 26px 10px 10px 10px; font-weight: bold; }
QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 5px; padding: 0; }
QGroupBox QLabel, QGroupBox QCheckBox, QGroupBox QRadioButton, QGroupBox QComboBox, QGroupBox QLineEdit, QGroupBox QSpinBox,
QGroupBox QPushButton, QGroupBox QTreeWidget, QGroupBox QPlainTextEdit, QGroupBox QToolButton { font-weight: normal; }

QTabWidget::pane { border: 0; border-top: 1px solid @border@; top: -1px; }
QTabBar { background: transparent; }
QTabBar::tab { background: transparent; color: @muted@; padding: 8px 12px 6px 12px; margin: 0 6px 0 0; border: 0; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: @text@; border-bottom: 2px solid @accent@; }
QTabBar::tab:hover:!selected { color: @text@; }

QPushButton { background: @button@; color: @text@; border: 1px solid @border@; border-bottom: 1px solid @borderStrong@; border-radius: 5px; padding: 5px 16px; min-height: 18px; min-width: 56px; }
QPushButton:hover { background: @hover@; }
QPushButton:pressed { background: @pressed@; }
QPushButton:default { border: 1px solid @accent@; }
QPushButton:disabled { color: @muted@; background: @bg@; border: 1px solid @border@; }
QPushButton:focus { outline: none; }

QLineEdit, QSpinBox, QDoubleSpinBox, QDateTimeEdit, QComboBox, QPlainTextEdit, QTextBrowser { background: @base@; color: @text@; border: 1px solid @border@; border-bottom: 1px solid @borderStrong@; border-radius: 5px; padding: 3px 7px; min-height: 20px; selection-background-color: @accent@; selection-color: #ffffff; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QDateTimeEdit:focus, QComboBox:focus, QPlainTextEdit:focus { border: 1px solid @accent@; border-bottom: 2px solid @accent@; }
QLineEdit:disabled, QSpinBox:disabled, QComboBox:disabled, QDateTimeEdit:disabled { color: @muted@; background: @bg@; }
QComboBox { padding-right: 22px; }
QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: center right; border: 0; width: 22px; }
QComboBox::down-arrow { image: url(@arrowDown@); width: 12px; height: 12px; }
QComboBox QAbstractItemView { background: @card@; border: 1px solid @borderStrong@; border-radius: 6px; selection-background-color: @sel@; selection-color: @text@; outline: 0; padding: 3px; }
QSpinBox, QDoubleSpinBox, QDateTimeEdit { padding-right: 20px; }
QSpinBox::up-button, QDoubleSpinBox::up-button, QDateTimeEdit::up-button { subcontrol-origin: border; subcontrol-position: top right; width: 18px; border: 0; background: transparent; }
QSpinBox::down-button, QDoubleSpinBox::down-button, QDateTimeEdit::down-button { subcontrol-origin: border; subcontrol-position: bottom right; width: 18px; border: 0; background: transparent; }
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow, QDateTimeEdit::up-arrow { image: url(@arrowUp@); width: 9px; height: 9px; }
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow, QDateTimeEdit::down-arrow { image: url(@arrowDown@); width: 9px; height: 9px; }

QCheckBox, QRadioButton { spacing: 8px; background: transparent; }
QCheckBox::indicator, QTreeView::indicator, QTreeWidget::indicator { width: 16px; height: 16px; border: 1px solid @borderStrong@; border-radius: 4px; background: @base@; }
QCheckBox::indicator:hover, QTreeView::indicator:hover { border-color: @accent@; }
QCheckBox::indicator:checked, QTreeView::indicator:checked, QTreeWidget::indicator:checked { background: @accent@; border-color: @accent@; image: url(:/icons/qss/check-white.svg); }
QCheckBox::indicator:disabled { background: @bg@; border-color: @border@; }
QCheckBox::indicator:checked:disabled { background: @scroll@; border-color: @scroll@; }
QRadioButton::indicator { width: 16px; height: 16px; border: 1px solid @borderStrong@; border-radius: 9px; background: @base@; }
QRadioButton::indicator:hover { border-color: @accent@; }
QRadioButton::indicator:checked { width: 8px; height: 8px; border: 5px solid @accent@; border-radius: 9px; background: @base@; }
QRadioButton::indicator:disabled { background: @bg@; border-color: @border@; }
QRadioButton::indicator:checked:disabled { border-color: @scroll@; }

QTreeView, QTreeWidget, QListView, QListWidget, QTableView { background: @base@; color: @text@; border: 0; outline: 0; alternate-background-color: @base@; }
QTreeView::item, QListView::item { padding: 3px 2px; border: 1px solid transparent; }
QTreeView::item:hover, QListView::item:hover { background: @hover@; }
QTreeView::item:selected, QListView::item:selected { background: @sel@; color: @text@; border: 1px solid @selBorder@; }
QTreeView::item:selected:!active, QListView::item:selected:!active { background: @sel@; color: @text@; border: 1px solid transparent; }
QTreeView#cardList, QTreeWidget#cardList { border: 1px solid @border@; border-radius: 6px; }
QHeaderView { background: @base@; }
QHeaderView::section { background: @base@; color: @text@; border: 0; border-right: 1px solid @border@; padding: 4px 8px; }

QProgressBar { background: @track@; border: 0; border-radius: 4px; min-height: 8px; max-height: 8px; text-align: center; color: transparent; }
QProgressBar::chunk { background: @accent@; border-radius: 4px; }

QScrollBar:vertical { background: transparent; width: 12px; margin: 0; }
QScrollBar::handle:vertical { background: @scroll@; border-radius: 3px; min-height: 28px; margin: 2px 3px; }
QScrollBar:horizontal { background: transparent; height: 12px; margin: 0; }
QScrollBar::handle:horizontal { background: @scroll@; border-radius: 3px; min-width: 28px; margin: 3px 2px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; border: 0; background: none; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }

QToolBar { background: transparent; border: 0; spacing: 4px; padding: 2px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 6px; padding: 5px; }
QToolButton:hover { background: @hover@; }
QToolButton:pressed { background: @pressed@; }
QToolButton:disabled { background: transparent; }
QToolButton::menu-indicator { image: none; }

QSplitter::handle { background: transparent; }
QStatusBar { background: transparent; color: @text@; }
QStatusBar::item { border: 0; }
QFrame#sep { background: @border@; max-height: 1px; min-height: 1px; border: 0; }
QLabel#muted { color: @muted@; }
QLabel#warn { color: @accent@; }
QLabel#err { color: #d13438; }
QLabel#statLabel { color: @text@; }
QLabel#statValue { font-weight: bold; }
QDialog, QMainWindow { background: @bg@; }
)");
    s.replace(QLatin1String("@arrowDown@"), arrowDown);
    s.replace(QLatin1String("@arrowUp@"), arrowUp);
    s.replace(QLatin1String("@checkText@"), dark ? QStringLiteral(":/icons/qss/check-dark.svg") : QStringLiteral(":/icons/qss/check-light.svg"));
    for (auto &c : colors)
        s.replace(QLatin1String(c.k), QLatin1String(dark ? c.dark : c.light));
    return s;
}

void Theme::apply()
{
    m_dark = computeDark();
    qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette p;
    auto set = [&](QPalette::ColorRole r, const char *c) { p.setColor(r, QColor(QLatin1String(c))); };
    auto setD = [&](QPalette::ColorRole r, const char *c) { p.setColor(QPalette::Disabled, r, QColor(QLatin1String(c))); };
    if (m_dark) {
        set(QPalette::Window, "#202020"); set(QPalette::WindowText, "#ffffff");
        set(QPalette::Base, "#272727"); set(QPalette::AlternateBase, "#2b2b2b");
        set(QPalette::Text, "#ffffff"); set(QPalette::Button, "#333333"); set(QPalette::ButtonText, "#ffffff");
        set(QPalette::Highlight, "#2b7cd3"); set(QPalette::HighlightedText, "#ffffff");
        set(QPalette::ToolTipBase, "#2b2b2b"); set(QPalette::ToolTipText, "#ffffff");
        set(QPalette::PlaceholderText, "#9d9d9d"); set(QPalette::Link, "#60cdff"); set(QPalette::LinkVisited, "#b4a0ff");
        set(QPalette::BrightText, "#ffffff"); set(QPalette::Light, "#4a4a4a"); set(QPalette::Mid, "#3d3d3d");
        set(QPalette::Dark, "#151515"); set(QPalette::Shadow, "#000000");
        setD(QPalette::Text, "#7a7a7a"); setD(QPalette::WindowText, "#7a7a7a"); setD(QPalette::ButtonText, "#7a7a7a");
    } else {
        set(QPalette::Window, "#f3f3f3"); set(QPalette::WindowText, "#1b1b1b");
        set(QPalette::Base, "#ffffff"); set(QPalette::AlternateBase, "#f7f7f7");
        set(QPalette::Text, "#1b1b1b"); set(QPalette::Button, "#fbfbfb"); set(QPalette::ButtonText, "#1b1b1b");
        set(QPalette::Highlight, "#0067c0"); set(QPalette::HighlightedText, "#ffffff");
        set(QPalette::ToolTipBase, "#ffffff"); set(QPalette::ToolTipText, "#1b1b1b");
        set(QPalette::PlaceholderText, "#8a8a8a"); set(QPalette::Link, "#0067c0"); set(QPalette::LinkVisited, "#6b3fa0");
        set(QPalette::BrightText, "#ffffff"); set(QPalette::Light, "#ffffff"); set(QPalette::Mid, "#c9c9c9");
        set(QPalette::Dark, "#a0a0a0"); set(QPalette::Shadow, "#000000");
        setD(QPalette::Text, "#9a9a9a"); setD(QPalette::WindowText, "#9a9a9a"); setD(QPalette::ButtonText, "#9a9a9a");
    }
    qApp->setPalette(p);
    qApp->setStyleSheet(qss(m_dark));
    m_icons.clear();
    emit changed();
}

QByteArray Theme::tinted(const QString &name, const QColor &c) const
{
    QFile f(QStringLiteral(":/icons/ui/") + name + QStringLiteral(".svg"));
    if (!f.open(QIODevice::ReadOnly))
        return QByteArray();
    QByteArray svg = f.readAll();
    svg.replace("currentColor", c.name(QColor::HexRgb).toLatin1());
    return svg;
}

QPixmap Theme::pixmap(const QString &name, int size, bool disabled)
{
    QColor c = disabled ? (m_dark ? QColor(0x6a, 0x6a, 0x6a) : QColor(0xb0, 0xb0, 0xb0)) : textColor();
    QByteArray svg = tinted(name, c);
    qreal dpr = qApp->devicePixelRatio();
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    if (!svg.isEmpty()) {
        QSvgRenderer r(svg);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        r.render(&p, QRectF(0, 0, size, size));
    }
    return pm;
}

QIcon Theme::icon(const QString &name)
{
    auto it = m_icons.constFind(name);
    if (it != m_icons.constEnd())
        return it.value();
    QIcon ic;
    for (int s : {16, 20, 24, 32, 48}) {
        ic.addPixmap(pixmap(name, s, false), QIcon::Normal);
        ic.addPixmap(pixmap(name, s, true), QIcon::Disabled);
    }
    m_icons.insert(name, ic);
    return ic;
}

QIcon Theme::folderIcon(bool up)
{
    // the desktop's folder icon when there is a theme, else the built in one
    if (!up) {
        QIcon t = QIcon::fromTheme(QStringLiteral("folder"));
        if (!t.isNull())
            return t;
    }
    return icon(up ? QStringLiteral("mt-folder-up") : QStringLiteral("mt-folder"));
}

QIcon Theme::fileIcon(const QMimeType &mt, bool isDir, bool isArchive)
{
    if (isDir)
        return folderIcon();
    if (mt.isValid()) {
        QIcon t = QIcon::fromTheme(mt.iconName());
        if (t.isNull())
            t = QIcon::fromTheme(mt.genericIconName());
        if (!t.isNull())
            return t;
    }
    if (isArchive)
        return icon(QStringLiteral("mt-archive"));
    QString n = mt.isValid() ? mt.name() : QString();
    if (n.startsWith(QLatin1String("image/")))
        return icon(QStringLiteral("mt-image"));
    if (n.startsWith(QLatin1String("audio/")))
        return icon(QStringLiteral("mt-audio"));
    if (n.startsWith(QLatin1String("video/")))
        return icon(QStringLiteral("mt-video"));
    if (n.startsWith(QLatin1String("text/x-")) || n.contains(QLatin1String("javascript")) || n.contains(QLatin1String("json")) || n.contains(QLatin1String("xml")))
        return icon(QStringLiteral("mt-code"));
    if (n.startsWith(QLatin1String("text/")))
        return icon(QStringLiteral("mt-text"));
    return icon(QStringLiteral("mt-file"));
}
