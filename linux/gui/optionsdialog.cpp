#include "optionsdialog.h"
#include "theme.h"
#include "uihelpers.h"
#include "util.h"
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QProcess>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QVBoxLayout>

QList<OptionsDialog::IntegrationItem> OptionsDialog::integrationState()
{
    QList<IntegrationItem> l;
    QString desktop = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, QStringLiteral("kgb-archiver.desktop"));
    l.append({tr("Application menu entry"), !desktop.isEmpty(), desktop});
    bool mime = QMimeDatabase().mimeTypeForName(QStringLiteral("application/x-kgb-archive")).isValid();
    l.append({tr("File type of .kgb archives"), mime, QStringLiteral("application/x-kgb-archive")});
    QString defApp;
    {
        QProcess p;
        p.start(QStringLiteral("xdg-mime"), {QStringLiteral("query"), QStringLiteral("default"), QStringLiteral("application/x-kgb-archive")});
        if (p.waitForFinished(1500))
            defApp = QString::fromLocal8Bit(p.readAllStandardOutput()).trimmed();
    }
    l.append({tr("Default program for .kgb archives"), defApp == QLatin1String("kgb-archiver.desktop"), defApp.isEmpty() ? tr("not set") : defApp});
    QString kio = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("kio/servicemenus/kgb-archiver.desktop"));
    if (kio.isEmpty())
        kio = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("kservices5/ServiceMenus/kgb-archiver.desktop"));
    l.append({tr("Dolphin context menu (KDE)"), !kio.isEmpty(), kio});
    QString naut = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("nautilus-python/extensions/kgb-archiver.py"));
    l.append({tr("Nautilus context menu (GNOME Files)"), !naut.isEmpty(), naut});
    return l;
}

OptionsDialog::OptionsDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Options"));
    setMinimumSize(560, 400);
    QSettings &st = Util::settings();
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 10, 14, 12);
    root->setSpacing(8);
    m_tabs = new QTabWidget;
    root->addWidget(m_tabs, 1);

    // ---- general ----
    QWidget *gen = new QWidget;
    auto *gl = new QVBoxLayout(gen);
    gl->setContentsMargins(0, 10, 0, 0);
    gl->setSpacing(8);
    m_language = new QComboBox;
    m_language->addItem(tr("System default"), QStringLiteral("system"));
    m_language->addItem(QStringLiteral("Polski"), QStringLiteral("pl"));
    m_language->addItem(QStringLiteral("English"), QStringLiteral("en"));
    m_oldLanguage = st.value(QStringLiteral("General/language"), QStringLiteral("system")).toString();
    int li = m_language->findData(m_oldLanguage);
    m_language->setCurrentIndex(li < 0 ? 0 : li);
    auto *ll = new QVBoxLayout;
    ll->addWidget(m_language);
    gl->addWidget(UiH::card(tr("Language (restart required)"), ll));

    m_theme = new QComboBox;
    m_theme->addItem(tr("System"), QStringLiteral("system"));
    m_theme->addItem(tr("Light"), QStringLiteral("light"));
    m_theme->addItem(tr("Dark"), QStringLiteral("dark"));
    int ti = m_theme->findData(st.value(QStringLiteral("General/theme"), QStringLiteral("system")).toString());
    m_theme->setCurrentIndex(ti < 0 ? 0 : ti);
    auto *tl = new QVBoxLayout;
    tl->addWidget(m_theme);
    gl->addWidget(UiH::card(tr("Theme"), tl));

    m_saveLayout = new QCheckBox(tr("Save the window layout on exit"));
    m_saveLayout->setChecked(st.value(QStringLiteral("General/saveLayout"), true).toBool());
    gl->addWidget(m_saveLayout);
    auto *rr = new QHBoxLayout;
    rr->addWidget(new QLabel(tr("Number of recent archives:")));
    m_recent = new QSpinBox;
    m_recent->setRange(0, 30);
    m_recent->setValue(st.value(QStringLiteral("General/recentCount"), 10).toInt());
    rr->addWidget(m_recent);
    rr->addStretch(1);
    gl->addLayout(rr);
    gl->addStretch(1);
    m_tabs->addTab(gen, tr("Main options"));

    // ---- file manager ----
    QWidget *fm = new QWidget;
    auto *fl = new QVBoxLayout(fm);
    fl->setContentsMargins(0, 12, 0, 0);
    fl->setSpacing(10);
    m_hidden = new QCheckBox(tr("Show hidden files"));
    m_hidden->setChecked(st.value(QStringLiteral("FileManager/showHidden"), false).toBool());
    m_archivesInTree = new QCheckBox(tr("Show archives in the directory tree"));
    m_archivesInTree->setChecked(st.value(QStringLiteral("FileManager/archivesInTree"), false).toBool());
    m_groups = new QCheckBox(tr("Show groups of files and directories in the file list"));
    m_groups->setChecked(st.value(QStringLiteral("FileManager/groups"), true).toBool());
    m_confirmDelete = new QCheckBox(tr("Ask before moving files to the trash"));
    m_confirmDelete->setChecked(st.value(QStringLiteral("FileManager/confirmDelete"), true).toBool());
    for (QCheckBox *b : {m_hidden, m_archivesInTree, m_groups, m_confirmDelete})
        fl->addWidget(b);
    fl->addStretch(1);
    m_tabs->addTab(fm, tr("File manager"));

    // ---- integration ----
    QWidget *in = new QWidget;
    auto *il = new QVBoxLayout(in);
    il->setContentsMargins(0, 12, 0, 0);
    il->setSpacing(8);
    QLabel *intro = new QLabel(tr("The desktop integration is installed by the package (or by \"cmake --install\"). This is what was found on this system:"));
    intro->setWordWrap(true);
    il->addWidget(intro);
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(6);
    int r = 0;
    for (const IntegrationItem &it : integrationState()) {
        // the name and, under it, the place found; both wrap, so nothing is clipped in a narrow dialog
        auto *text = new QVBoxLayout;
        text->setSpacing(1);
        QLabel *what = new QLabel(it.what);
        what->setWordWrap(true);
        text->addWidget(what);
        QLabel *d = new QLabel(it.detail);
        d->setObjectName(QStringLiteral("muted"));
        d->setWordWrap(true);
        d->setTextInteractionFlags(Qt::TextSelectableByMouse);
        d->setVisible(!it.detail.isEmpty());
        text->addWidget(d);
        grid->addLayout(text, r, 0);
        QLabel *state = new QLabel(it.installed ? tr("Installed") : tr("Not installed"));
        state->setObjectName(it.installed ? QStringLiteral("statValue") : QStringLiteral("muted"));
        grid->addWidget(state, r, 1, Qt::AlignTop);
        r++;
    }
    grid->setColumnStretch(0, 1);
    il->addWidget(UiH::card(tr("Desktop integration"), grid));
    QPushButton *def = new QPushButton(tr("Open .kgb archives with KGB Archiver"));
    connect(def, &QPushButton::clicked, this, [this]() {
        int rc = QProcess::execute(QStringLiteral("xdg-mime"), {QStringLiteral("default"), QStringLiteral("kgb-archiver.desktop"), QStringLiteral("application/x-kgb-archive")});
        if (rc != 0)
            QMessageBox::warning(this, tr("Options"), tr("Cannot run xdg-mime."));
        else
            QMessageBox::information(this, tr("Options"), tr("KGB Archiver is now the default program for .kgb archives."));
    });
    auto *dr = new QHBoxLayout;
    dr->addWidget(def);
    dr->addStretch(1);
    il->addLayout(dr);
    il->addStretch(1);
    m_tabs->addTab(in, tr("Integration"));

    root->addLayout(UiH::buttons(this, tr("OK"), tr("Cancel")));
}

void OptionsDialog::setCurrentTab(int index) { m_tabs->setCurrentIndex(index); }

void OptionsDialog::accept()
{
    QSettings &st = Util::settings();
    QString lang = m_language->currentData().toString();
    m_languageChanged = lang != m_oldLanguage;
    st.setValue(QStringLiteral("General/language"), lang);
    st.setValue(QStringLiteral("General/theme"), m_theme->currentData().toString());
    st.setValue(QStringLiteral("General/saveLayout"), m_saveLayout->isChecked());
    st.setValue(QStringLiteral("General/recentCount"), m_recent->value());
    st.setValue(QStringLiteral("FileManager/showHidden"), m_hidden->isChecked());
    st.setValue(QStringLiteral("FileManager/archivesInTree"), m_archivesInTree->isChecked());
    st.setValue(QStringLiteral("FileManager/groups"), m_groups->isChecked());
    st.setValue(QStringLiteral("FileManager/confirmDelete"), m_confirmDelete->isChecked());
    st.sync();
    if (m_languageChanged)
        QMessageBox::information(this, tr("Options"), tr("The language will change after the program is restarted."));
    QDialog::accept();
}
