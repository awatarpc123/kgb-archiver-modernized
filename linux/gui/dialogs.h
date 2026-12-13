// dialogs.h - the small dialogs: password, overwrite confirmation, column chooser, archive information, file
// properties and About.
#pragma once
#include <QDateTime>
#include <QDialog>
#include <QFileInfo>
#include <QList>
#include "engine.h"

class QCheckBox;
class QLineEdit;
class QDateTimeEdit;
class QLabel;

// "Archive protected with a password"
class PasswordDialog : public QDialog {
    Q_OBJECT
public:
    explicit PasswordDialog(QWidget *parent = nullptr, const QString &archiveName = QString(), const QString &note = QString());
    QString password() const;
    void setPassword(const QString &p);
    static bool ask(QWidget *parent, const QString &archiveName, QString &password, const QString &note = QString());

private:
    QLineEdit *m_edit;
};

// "Confirm file overwrite": the existing file against the one from the archive
class OverwriteDialog : public QDialog {
    Q_OBJECT
public:
    enum Choice { YesToAll, Yes, No, NoToAll };
    OverwriteDialog(const QFileInfo &existing, const kgbeng::Entry &incoming, QWidget *parent = nullptr);
    Choice choice() const { return m_choice; }

private:
    Choice m_choice = NoToAll;
};

class ColumnsDialog : public QDialog {
    Q_OBJECT
public:
    // names/visible: name, size, type, created, modified, accessed, attributes
    explicit ColumnsDialog(const QList<bool> &visible, QWidget *parent = nullptr);
    QList<bool> visible() const;

private:
    QList<QCheckBox *> m_boxes;
};

class InformationDialog : public QDialog {
    Q_OBJECT
public:
    InformationDialog(const QString &archivePath, const kgbeng::ArchiveInfo &info, QWidget *parent = nullptr);
};

// properties of a file on the disk (editable: name, times, permissions) or of an entry of an archive (read only)
class PropertiesDialog : public QDialog {
    Q_OBJECT
public:
    explicit PropertiesDialog(const QFileInfo &file, QWidget *parent = nullptr);
    PropertiesDialog(const kgbeng::Entry &entry, QWidget *parent = nullptr);
    // applies the changes to the file; returns false (with a message) on failure
    bool apply();
    QString newPath() const { return m_newPath; }
    void accept() override;

private:
    void buildUi(const QIcon &icon, const QString &name, const QString &type, quint64 size, const QString &location,
                 const QDateTime &created, const QDateTime &modified, const QDateTime &accessed, bool editable);
    QFileInfo m_file;
    QString m_newPath;
    QLineEdit *m_name = nullptr;
    QDateTimeEdit *m_modified = nullptr, *m_accessed = nullptr;
    QList<QCheckBox *> m_perm;
    bool m_editable = false;
};

class AboutDialog : public QDialog {
    Q_OBJECT
public:
    explicit AboutDialog(QWidget *parent = nullptr);
};
