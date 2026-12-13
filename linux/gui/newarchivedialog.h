// newarchivedialog.h - the "New archive" window (like newArchive.h of the Windows program): archive name, algorithm and
// level, password, multithreading options and the list of the files to compress.
#pragma once
#include <QDialog>
#include <QStringList>
#include "engine.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QTabWidget;
class QTreeWidget;

class NewArchiveDialog : public QDialog {
    Q_OBJECT
public:
    explicit NewArchiveDialog(const QStringList &files = QStringList(), const QString &archivePath = QString(), QWidget *parent = nullptr);

    // what to run (valid after validate() succeeded)
    kgbeng::JobSpec spec() const;
    QString archivePath() const;
    QStringList files() const;
    bool showAfter() const;

    // programmatic access (tests, the command line modes)
    void setArchivePath(const QString &p);
    void setAlgorithm(int a);
    void setLevel(int l);
    void setCompat(bool on);
    void setThreads(int t);			// 0 = automatic
    void setBlockMiB(int mib);		// 0 = default
    void setPassword(const QString &password, const QString &confirm);
    void addFiles(const QStringList &paths);
    void setCurrentTab(int index);
    // the checks of the OK button; shows a message and returns false when something is wrong
    bool validate();
    bool useV3() const;
    QString memoryText() const;
    // a suggested archive path for the given files ("<name>.kgb" next to them)
    static QString suggestedArchive(const QStringList &files);

    void accept() override;

private slots:
    void updateState();
    void browse();
    void addDirectory();
    void addFile();
    void removeSelected();

private:
    int blockMiB() const;
    int threadCount() const;
    unsigned perThreadMB() const;
    unsigned long long neededMB() const;
    QString description() const;
    void saveSettings() const;

    QTabWidget *m_tabs;
    QLineEdit *m_archive, *m_password, *m_confirm;
    QCheckBox *m_show, *m_compat, *m_sfx, *m_showAfter;
    QRadioButton *m_kgb, *m_zip;
    QComboBox *m_algorithm, *m_level, *m_threads, *m_block;
    QLabel *m_memory, *m_desc, *m_pwNote;
    QTreeWidget *m_list;
    QPushButton *m_remove, *m_ok;
};
