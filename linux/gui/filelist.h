// filelist.h - the list on the right side of the main window: columns (name, size, type, dates, attributes), optional
// groups (Directories / Archives / Files) like the list view of the Windows program, sorting inside the groups, drag
// and drop of files.
#pragma once
#include <QDateTime>
#include <QIcon>
#include <QList>
#include <QTreeWidget>
#include <QVector>

struct FileRow {
    QString name;
    QString path;			// real path (directory mode) or the path inside the archive (archive mode)
    bool isDir = false;
    bool isArchive = false;
    bool isUp = false;		// the ".." row
    bool isNote = false;	// an informational row (not selectable)
    quint64 size = 0;
    bool hasSize = true;
    QDateTime created, modified, accessed;
    QString type;
    QString attrs;
    QIcon icon;
};

class FileList : public QTreeWidget {
    Q_OBJECT
public:
    enum Column { ColName, ColSize, ColType, ColCreated, ColModified, ColAccessed, ColAttributes, ColCount };

    explicit FileList(QWidget *parent = nullptr);

    // groups: titles of the groups for directories, archives and files; empty = no groups
    void setRows(const QVector<FileRow> &rows, bool groups, const QStringList &groupTitles);
    QVector<FileRow> selectedRows() const;
    QVector<FileRow> allRows() const { return m_rows; }
    FileRow rowOf(QTreeWidgetItem *item) const;

    void setColumnsVisible(const QList<bool> &v);
    QList<bool> columnsVisible() const;
    QString headerState() const;
    void restoreHeaderState(const QString &state);

signals:
    void rowActivated(const FileRow &row);
    void filesDropped(const QStringList &paths, const QString &targetDir);
    void contextRequested(const QPoint &globalPos);

protected:
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;

private slots:
    void onSortClicked(int column);

private:
    void rebuild();
    static bool lessThan(const FileRow &a, const FileRow &b, int column, Qt::SortOrder order);

    QVector<FileRow> m_rows;
    bool m_groups = true;
    QStringList m_titles;
    int m_sortColumn = ColName;
    Qt::SortOrder m_sortOrder = Qt::AscendingOrder;
    QList<bool> m_visible;
};
