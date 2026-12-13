// extractdialog.h - the "Extract archive" window (like Extract.h of the Windows program): destination, password,
// what to do with files that already exist, which files, and a few options.
#pragma once
#include <QDialog>
#include <QStringList>
#include "engine.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QRadioButton;
class QTabWidget;
class QTreeWidget;

struct ExtractOptions {
    enum Overwrite { Never = 0, Ask = 1, All = 2 };
    QString destination;
    QString password;
    int overwrite = Ask;
    QStringList selection;			// archive paths ('/') of the files to extract; empty = everything
    bool openDestination = false;
    bool deleteArchive = false;
};

class ExtractDialog : public QDialog {
    Q_OBJECT
public:
    ExtractDialog(const QString &archivePath, const kgbeng::ArchiveInfo &info, const QString &password, const QStringList &preselected = QStringList(),
                  QWidget *parent = nullptr);
    ExtractOptions options() const;

    void setDestination(const QString &d);
    void setOverwrite(int mode);
    void setPassword(const QString &p);
    void setCurrentTab(int index);
    bool validate();
    void accept() override;
    static QString defaultDestination(const QString &archivePath);

private:
    QString m_archive;
    kgbeng::ArchiveInfo m_info;
    QTabWidget *m_tabs;
    QLineEdit *m_dest, *m_password = nullptr;
    QRadioButton *m_never, *m_ask, *m_all;
    QCheckBox *m_open, *m_delete, *m_show = nullptr;
    QTreeWidget *m_files = nullptr;
};
