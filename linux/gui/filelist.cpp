#include "filelist.h"
#include "theme.h"
#include "util.h"
#include <QApplication>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QHeaderView>
#include <QMimeData>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QUrl>

static const int GroupRole = Qt::UserRole + 1;
static const int RowRole = Qt::UserRole;

namespace {

// draws the title of a group with a thin line after it (like the groups of the Windows list view)
class GroupDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        if (!idx.data(GroupRole).toBool()) {
            QStyledItemDelegate::paint(p, opt, idx);
            return;
        }
        p->save();
        QFont f = opt.font;
        f.setBold(true);
        p->setFont(f);
        p->setPen(Theme::instance().mutedText());
        QRect r = opt.rect.adjusted(4, 0, 0, 0);
        QString t = idx.data(Qt::DisplayRole).toString();
        p->drawText(r, Qt::AlignLeft | Qt::AlignBottom, t);
        int w = QFontMetrics(f).horizontalAdvance(t);
        QColor line = Theme::instance().isDark() ? QColor(0x3d, 0x3d, 0x3d) : QColor(0xe0, 0xe0, 0xe0);
        p->setPen(line);
        int y = opt.rect.bottom() - QFontMetrics(f).height() / 2 + 1;
        p->drawLine(r.left() + w + 10, y, opt.rect.right() - 6, y);
        p->restore();
    }
    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(opt, idx);
        if (idx.data(GroupRole).toBool())
            s.setHeight(s.height() + 12);
        return s;
    }
};

}	// namespace

FileList::FileList(QWidget *parent) : QTreeWidget(parent)
{
    setColumnCount(ColCount);
    setHeaderLabels({tr("Name"), tr("Size"), tr("Type"), tr("Created"), tr("Last modified"), tr("Last accessed"), tr("Attributes")});
    setRootIsDecorated(false);
    setIndentation(0);
    setUniformRowHeights(false);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setAllColumnsShowFocus(true);
    setFrameShape(QFrame::NoFrame);
    setItemDelegate(new GroupDelegate(this));
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setExpandsOnDoubleClick(false);
    setIconSize(QSize(18, 18));
    setDragEnabled(true);
    setAcceptDrops(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::CopyAction);
    header()->setSectionsClickable(true);
    header()->setSortIndicatorShown(true);
    header()->setStretchLastSection(false);
    header()->setSectionResizeMode(ColName, QHeaderView::Stretch);
    header()->setMinimumSectionSize(60);
    header()->setSortIndicator(m_sortColumn, m_sortOrder);
        setColumnWidth(ColSize, 80);
    setColumnWidth(ColType, 150);
    setColumnWidth(ColCreated, 145);
    setColumnWidth(ColModified, 165);
    setColumnWidth(ColAccessed, 145);
    setColumnWidth(ColAttributes, 85);
    m_visible = {true, true, true, false, true, false, true};
    setColumnsVisible(m_visible);
    connect(header(), &QHeaderView::sectionClicked, this, &FileList::onSortClicked);
    connect(this, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *it, int) {
        FileRow r = rowOf(it);
        if (!r.name.isEmpty() && !r.isNote)
            emit rowActivated(r);
    });
    connect(this, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *it, int) {
        FileRow r = rowOf(it);
        if (!r.name.isEmpty() && !r.isNote)
            emit rowActivated(r);
    });
}

void FileList::setColumnsVisible(const QList<bool> &v)
{
    m_visible = v;
    for (int c = 0; c < ColCount; c++)
        setColumnHidden(c, c == ColName ? false : !(c < v.size() ? v[c] : true));
}

QList<bool> FileList::columnsVisible() const { return m_visible; }

QString FileList::headerState() const { return QString::fromLatin1(header()->saveState().toBase64()); }

void FileList::restoreHeaderState(const QString &state)
{
    if (!state.isEmpty())
        header()->restoreState(QByteArray::fromBase64(state.toLatin1()));
    // restoreState also brings back the visibility of the columns
    for (int c = 0; c < ColCount && c < m_visible.size(); c++)
        m_visible[c] = !isColumnHidden(c);
    m_visible[ColName] = true;
    setColumnsVisible(m_visible);
}

void FileList::onSortClicked(int column)
{
    if (m_sortColumn == column)
        m_sortOrder = m_sortOrder == Qt::AscendingOrder ? Qt::DescendingOrder : Qt::AscendingOrder;
    else {
        m_sortColumn = column;
        m_sortOrder = Qt::AscendingOrder;
    }
    header()->setSortIndicator(m_sortColumn, m_sortOrder);
    rebuild();
}

bool FileList::lessThan(const FileRow &a, const FileRow &b, int column, Qt::SortOrder order)
{
    if (a.isUp != b.isUp)
        return a.isUp;
    int c = 0;
    switch (column) {
    case ColSize: c = a.size < b.size ? -1 : (a.size > b.size ? 1 : 0); break;
    case ColType: c = QString::localeAwareCompare(a.type, b.type); break;
    case ColCreated: c = a.created < b.created ? -1 : (a.created > b.created ? 1 : 0); break;
    case ColModified: c = a.modified < b.modified ? -1 : (a.modified > b.modified ? 1 : 0); break;
    case ColAccessed: c = a.accessed < b.accessed ? -1 : (a.accessed > b.accessed ? 1 : 0); break;
    case ColAttributes: c = QString::compare(a.attrs, b.attrs); break;
    default: break;
    }
    if (c == 0)
        c = QString::localeAwareCompare(a.name, b.name);
    return order == Qt::AscendingOrder ? c < 0 : c > 0;
}

void FileList::setRows(const QVector<FileRow> &rows, bool groups, const QStringList &titles)
{
    m_rows = rows;
    m_groups = groups;
    m_titles = titles;
    rebuild();
}

static int groupOf(const FileRow &r)
{
    if (r.isNote)
        return 2;
    return (r.isDir || r.isUp) ? 0 : (r.isArchive ? 1 : 2);
}

void FileList::rebuild()
{
    clear();
    QVector<int> order(m_rows.size());
    for (int i = 0; i < order.size(); i++)
        order[i] = i;
    std::stable_sort(order.begin(), order.end(), [this](int x, int y) { return lessThan(m_rows[x], m_rows[y], m_sortColumn, m_sortOrder); });

    bool useGroups = m_groups && m_titles.size() >= 3;
    QTreeWidgetItem *groupItems[3] = {nullptr, nullptr, nullptr};
    if (useGroups) {
        bool has[3] = {false, false, false};
        for (const FileRow &r : m_rows)
            has[groupOf(r)] = true;
        for (int g = 0; g < 3; g++) {
            if (!has[g])
                continue;
            groupItems[g] = new QTreeWidgetItem(this);
            groupItems[g]->setText(0, m_titles[g]);
            groupItems[g]->setData(0, GroupRole, true);
            groupItems[g]->setData(0, RowRole, -1);
            groupItems[g]->setFlags(Qt::ItemIsEnabled);
            groupItems[g]->setFirstColumnSpanned(true);
        }
    }
    for (int idx : order) {
        const FileRow &r = m_rows[idx];
        QTreeWidgetItem *it = useGroups ? new QTreeWidgetItem(groupItems[groupOf(r)]) : new QTreeWidgetItem(this);
        it->setData(0, RowRole, idx);
        it->setText(ColName, r.name);
        it->setIcon(ColName, r.icon);
        if (r.isNote) {
            it->setFlags(Qt::ItemIsEnabled);
            it->setFirstColumnSpanned(true);
            continue;
        }
        it->setText(ColSize, r.isDir || !r.hasSize ? QString() : Util::formatSize(r.size));
        it->setTextAlignment(ColSize, Qt::AlignRight | Qt::AlignVCenter);
        it->setText(ColType, r.type);
        it->setText(ColCreated, Util::formatDate(r.created));
        it->setText(ColModified, Util::formatDate(r.modified));
        it->setText(ColAccessed, Util::formatDate(r.accessed));
        it->setText(ColAttributes, r.attrs);
        it->setToolTip(ColName, r.name);
    }
    for (int g = 0; g < 3; g++)
        if (groupItems[g]) {
            groupItems[g]->setExpanded(true);
            groupItems[g]->setFirstColumnSpanned(true);
        }
}

FileRow FileList::rowOf(QTreeWidgetItem *item) const
{
    if (!item)
        return FileRow();
    int i = item->data(0, RowRole).toInt();
    if (item->data(0, GroupRole).toBool() || i < 0 || i >= m_rows.size())
        return FileRow();
    return m_rows[i];
}

QVector<FileRow> FileList::selectedRows() const
{
    QVector<FileRow> r;
    for (QTreeWidgetItem *it : selectedItems()) {
        FileRow row = rowOf(it);
        if (!row.name.isEmpty() && !row.isUp && !row.isNote)
            r.push_back(row);
    }
    return r;
}

QMimeData *FileList::mimeData(const QList<QTreeWidgetItem *> &items) const
{
    QList<QUrl> urls;
    for (QTreeWidgetItem *it : items) {
        FileRow r = rowOf(it);
        // only real files can be dragged out (the entries of an archive are not on the disk)
        if (!r.name.isEmpty() && !r.isUp && QFileInfo::exists(r.path))
            urls << QUrl::fromLocalFile(r.path);
    }
    if (urls.isEmpty())
        return nullptr;
    QMimeData *m = new QMimeData;
    m->setUrls(urls);
    return m;
}

void FileList::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->source() != this && e->mimeData()->hasUrls())
        e->acceptProposedAction();
    else
        e->ignore();
}

void FileList::dragMoveEvent(QDragMoveEvent *e)
{
    if (e->source() != this && e->mimeData()->hasUrls())
        e->acceptProposedAction();
    else
        e->ignore();
}

void FileList::dropEvent(QDropEvent *e)
{
    if (e->source() == this || !e->mimeData()->hasUrls()) {
        e->ignore();
        return;
    }
    QStringList paths;
    for (const QUrl &u : e->mimeData()->urls())
        if (u.isLocalFile())
            paths << u.toLocalFile();
    if (paths.isEmpty()) {
        e->ignore();
        return;
    }
    QString target;
    FileRow r = rowOf(itemAt(e->position().toPoint()));
    if (r.isDir && !r.isUp)
        target = r.path;
    e->acceptProposedAction();
    emit filesDropped(paths, target);
}

void FileList::contextMenuEvent(QContextMenuEvent *e)
{
    QTreeWidgetItem *it = itemAt(e->pos());
    if (it && !it->isSelected() && !it->data(0, GroupRole).toBool()) {
        clearSelection();
        it->setSelected(true);
        setCurrentItem(it);
    } else if (!it) {
        clearSelection();
    }
    emit contextRequested(e->globalPos());
}
