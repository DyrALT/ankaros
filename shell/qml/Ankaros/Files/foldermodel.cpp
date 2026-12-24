#include "foldermodel.h"

#include "fileoperations.h"
#include "filetypes.h"
#include "searchtext.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>

#include <algorithm>

namespace {

namespace searchtext = ankaros::searchtext;

constexpr int refreshDelay = 80;
constexpr qsizetype maxResults = 500;

} // namespace

FolderModel::FolderModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // Bir kopyalama yüzlerce bildirim gönderebilir, hepsi tek seferde okunur
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(refreshDelay);
    connect(&m_refresh, &QTimer::timeout, this, &FolderModel::refresh);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        if (!m_refresh.isActive())
            m_refresh.start();
    });
}

FolderModel::~FolderModel()
{
    stopSearch();
}

int FolderModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QHash<int, QByteArray> FolderModel::roleNames() const
{
    return {{PathRole, "path"}, {NameRole, "name"},     {FolderRole, "folder"},
            {IconRole, "icon"}, {TypeRole, "type"},     {SizeRole, "size"},
            {DateRole, "date"}, {OriginRole, "origin"}, {SelectedRole, "selected"}};
}

QVariant FolderModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_entries.size())
        return {};
    const Entry &entry = m_entries.at(index.row());
    switch (role) {
    case PathRole:
        return entry.path;
    case Qt::DisplayRole:
    case NameRole:
        return entry.name;
    case FolderRole:
        return entry.folder;
    case IconRole:
        return entry.icon;
    case TypeRole:
        return entry.type;
    case SizeRole:
        return entry.folder ? QStringLiteral("—") : filetypes::size(entry.size);
    case DateRole:
        return filetypes::date(entry.time);
    case OriginRole:
        return entry.origin;
    case SelectedRole:
        return m_selected.contains(entry.path);
    default:
        return {};
    }
}

bool FolderModel::isTrash() const
{
    return m_path == fileoperations::trashFolder();
}

void FolderModel::setPath(const QString &path)
{
    const QString clean = path.isEmpty() ? path : QDir::cleanPath(path);
    if (clean == m_path)
        return;
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());
    m_path = clean;
    m_wanted.clear();
    m_current.clear();
    if (isTrash())
        QDir().mkpath(m_path); // yokken izlenemez
    if (!m_path.isEmpty())
        m_watcher.addPath(m_path);
    // Eski klasörün satırları tek tek değil bir kerede gider
    beginResetModel();
    m_entries.clear();
    endResetModel();
    setSelection({});
    const bool hadQuery = !m_query.isEmpty();
    m_query.clear();
    emit pathChanged();
    if (hadQuery)
        emit queryChanged();
    refresh();
}

void FolderModel::setQuery(const QString &query)
{
    if (query == m_query)
        return;
    m_query = query;
    emit queryChanged();
    setSelection({});
    refresh();
}

void FolderModel::setShowHidden(bool show)
{
    if (show == m_showHidden)
        return;
    m_showHidden = show;
    emit showHiddenChanged();
    refresh();
}

void FolderModel::sortBy(const QString &key)
{
    if (key == m_sortKey) {
        m_descending = !m_descending;
    } else {
        m_sortKey = key;
        m_descending = false;
    }
    emit sortChanged();
    apply(m_entries);
}

FolderModel::Entry FolderModel::makeEntry(const QFileInfo &file)
{
    Entry entry;
    entry.path = file.filePath();
    entry.name = file.fileName();
    entry.folder = file.isDir();
    entry.icon = filetypes::icon(file);
    entry.type = filetypes::description(file);
    entry.time = file.lastModified();
    entry.size = entry.folder ? 0 : file.size();
    return entry;
}

QList<FolderModel::Entry> FolderModel::readFolder()
{
    QList<Entry> entries;
    if (m_path.isEmpty())
        return entries;
    if (isTrash()) {
        for (const fileoperations::TrashEntry &item : fileoperations::trashEntries()) {
            Entry entry = makeEntry(QFileInfo(item.path));
            entry.time = item.deleted;
            if (!item.original.isEmpty()) {
                entry.name = QFileInfo(item.original).fileName();
                entry.origin = QFileInfo(item.original).dir().dirName();
                if (QFileInfo(item.original).absolutePath() == QDir::homePath())
                    entry.origin = tr("Ev");
            }
            entries.append(entry);
        }
        setError({});
        return entries;
    }
    const QDir folder(m_path);
    if (!folder.exists())
        setError(tr("Bu klasör artık yok."));
    else if (!folder.isReadable())
        setError(tr("Bu klasörü açma iznin yok."));
    else
        setError({});
    QDir::Filters filters = QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot;
    if (m_showHidden)
        filters |= QDir::Hidden;
    for (const QFileInfo &file : folder.entryInfoList(filters, QDir::NoSort)) {
        // Süren bir kopyanın geçici adı (fileoperations.cpp)
        if (!file.fileName().startsWith(QLatin1String(".ankaros-")))
            entries.append(makeEntry(file));
    }
    return entries;
}

void FolderModel::refresh()
{
    stopSearch();
    // Silinip yeniden oluşturulan klasör izlenmeyi bırakır
    if (!m_path.isEmpty() && m_watcher.directories().isEmpty() && QFileInfo::exists(m_path))
        m_watcher.addPath(m_path);
    if (m_query.isEmpty()) {
        apply(readFolder());
    } else if (isTrash()) {
        QList<Entry> entries = readFolder();
        entries.removeIf([needle = searchtext::fold(m_query)](const Entry &entry) {
            return !searchtext::fold(entry.name).contains(needle);
        });
        apply(entries);
    } else {
        startSearch();
    }
}

void FolderModel::startSearch()
{
    m_searchCancelled = std::make_shared<std::atomic<bool>>(false);
    m_searching = true;
    emit searchingChanged();
    QThread *thread = QThread::create([this, cancelled = m_searchCancelled, root = m_path,
                                       needle = searchtext::fold(m_query), hidden = m_showHidden] {
        QList<Entry> found;
        QDir::Filters filters = QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot;
        if (hidden)
            filters |= QDir::Hidden;
        // Sembolik bağlantıların içine girilmez (döngü olabilir)
        QDirIterator iterator(root, filters, QDirIterator::Subdirectories);
        while (iterator.hasNext() && !*cancelled && found.size() < maxResults) {
            iterator.next();
            if (searchtext::fold(iterator.fileName()).contains(needle))
                found.append(makeEntry(iterator.fileInfo()));
        }
        // stopSearch iş parçacığını bekler, this burada hâlâ vardır. Eski aramanın sonucu atılır.
        QMetaObject::invokeMethod(
            this,
            [this, cancelled, found] {
                if (*cancelled)
                    return;
                m_searching = false;
                emit searchingChanged();
                apply(found);
            },
            Qt::QueuedConnection);
    });
    m_search = thread;
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void FolderModel::stopSearch()
{
    if (m_searchCancelled)
        *m_searchCancelled = true;
    if (m_search) {
        m_search->wait();
        m_search = nullptr;
    }
    if (m_searching) {
        m_searching = false;
        emit searchingChanged();
    }
}

bool FolderModel::lessThan(const Entry &a, const Entry &b) const
{
    // Klasörler hep önce
    if (a.folder != b.folder)
        return a.folder;
    int order = 0;
    if (m_sortKey == QLatin1String("date"))
        order = a.time < b.time ? -1 : a.time > b.time ? 1 : 0;
    else if (m_sortKey == QLatin1String("size"))
        order = a.size < b.size ? -1 : a.size > b.size ? 1 : 0;
    else if (m_sortKey == QLatin1String("type"))
        order =
            filetypes::compareNames(isTrash() ? a.origin : a.type, isTrash() ? b.origin : b.type);
    if (order == 0)
        order = filetypes::compareNames(a.name, b.name);
    if (order == 0)
        order = a.path.compare(b.path);
    return m_descending ? order > 0 : order < 0;
}

void FolderModel::apply(QList<Entry> entries)
{
    std::sort(entries.begin(), entries.end(),
              [this](const Entry &a, const Entry &b) { return lessThan(a, b); });
    const qsizetype before = m_entries.size();
    QSet<QString> paths;
    for (const Entry &entry : std::as_const(entries))
        paths.insert(entry.path);

    // Bütün liste yeniden kurulmaz: ad değiştirme kutusu ve kaydırma yerinde kalsın
    for (int row = int(m_entries.size()) - 1; row >= 0; --row) {
        if (paths.contains(m_entries.at(row).path))
            continue;
        beginRemoveRows({}, row, row);
        m_entries.removeAt(row);
        endRemoveRows();
    }
    if (m_entries.isEmpty() && !entries.isEmpty()) {
        beginInsertRows({}, 0, int(entries.size()) - 1);
        m_entries = entries;
        endInsertRows();
    }
    QSet<QString> known;
    for (const Entry &entry : std::as_const(m_entries))
        known.insert(entry.path);
    for (int row = 0; row < entries.size(); ++row) {
        const Entry &entry = entries.at(row);
        if (row < m_entries.size() && m_entries.at(row).path == entry.path) {
            if (!(m_entries.at(row) == entry)) {
                m_entries[row] = entry;
                emit dataChanged(index(row), index(row));
            }
        } else if (known.contains(entry.path)) {
            int from = row + 1;
            while (m_entries.at(from).path != entry.path)
                ++from;
            beginMoveRows({}, from, from, {}, row);
            m_entries.move(from, row);
            endMoveRows();
            m_entries[row] = entry;
            emit dataChanged(index(row), index(row));
        } else {
            beginInsertRows({}, row, row);
            m_entries.insert(row, entry);
            endInsertRows();
        }
    }
    if (m_entries.size() != before)
        emit countChanged();

    QSet<QString> selected = m_selected;
    selected.intersect(paths);
    if (!m_wanted.isEmpty()) {
        QSet<QString> arrived;
        for (const QString &path : std::as_const(m_wanted)) {
            if (paths.contains(path))
                arrived.insert(path);
        }
        if (!arrived.isEmpty()) {
            m_current = m_wanted.first();
            m_wanted.clear();
            setSelection(arrived);
            emit revealed(currentIndex());
            return;
        }
    }
    setSelection(selected);
}

void FolderModel::setError(const QString &error)
{
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

QString FolderModel::pathAt(int row) const
{
    return row >= 0 && row < m_entries.size() ? m_entries.at(row).path : QString();
}

bool FolderModel::isFolder(int row) const
{
    return row >= 0 && row < m_entries.size() && m_entries.at(row).folder;
}

bool FolderModel::isSelected(int row) const
{
    return m_selected.contains(pathAt(row));
}

int FolderModel::indexOf(const QString &path) const
{
    for (int row = 0; row < m_entries.size(); ++row) {
        if (m_entries.at(row).path == path)
            return row;
    }
    return -1;
}

int FolderModel::currentIndex() const
{
    return m_current.isEmpty() ? -1 : indexOf(m_current);
}

QStringList FolderModel::selectedPaths() const
{
    // Listedeki sırayla
    QStringList paths;
    for (const Entry &entry : m_entries) {
        if (m_selected.contains(entry.path))
            paths.append(entry.path);
    }
    return paths;
}

QString FolderModel::selectedSize() const
{
    qint64 total = 0;
    for (const Entry &entry : m_entries) {
        if (!m_selected.contains(entry.path))
            continue;
        if (entry.folder)
            return {};
        total += entry.size;
    }
    return m_selected.isEmpty() ? QString() : filetypes::size(total);
}

void FolderModel::setSelection(QSet<QString> selected)
{
    const QSet<QString> old = m_selected;
    m_selected = std::move(selected);
    for (int row = 0; row < m_entries.size(); ++row) {
        const QString &path = m_entries.at(row).path;
        if (old.contains(path) != m_selected.contains(path))
            emit dataChanged(index(row), index(row), {SelectedRole});
    }
    emit selectionChanged();
}

void FolderModel::select(int row)
{
    m_current = pathAt(row);
    setSelection(m_current.isEmpty() ? QSet<QString>() : QSet<QString>{m_current});
}

void FolderModel::toggle(int row)
{
    const QString path = pathAt(row);
    if (path.isEmpty())
        return;
    m_current = path;
    QSet<QString> selected = m_selected;
    if (!selected.remove(path))
        selected.insert(path);
    setSelection(selected);
}

void FolderModel::selectTo(int row)
{
    if (row < 0 || row >= m_entries.size())
        return;
    // Başlangıç satırı değişmez: art arda Shift+tıklama hep aynı yerden ölçülür
    const int from = std::max(0, currentIndex());
    if (m_current.isEmpty())
        m_current = pathAt(from);
    QSet<QString> selected;
    for (int i = std::min(from, row); i <= std::max(from, row); ++i)
        selected.insert(pathAt(i));
    setSelection(selected);
}

void FolderModel::selectAll()
{
    QSet<QString> selected;
    for (const Entry &entry : std::as_const(m_entries))
        selected.insert(entry.path);
    setSelection(selected);
}

void FolderModel::clearSelection()
{
    m_current.clear();
    if (!m_selected.isEmpty())
        setSelection({});
}

void FolderModel::selectRows(const QList<int> &rows, const QStringList &base)
{
    QSet<QString> selected(base.begin(), base.end());
    for (const int row : rows) {
        if (row >= 0 && row < m_entries.size())
            selected.insert(pathAt(row));
    }
    if (selected != m_selected)
        setSelection(selected);
}

void FolderModel::selectPaths(const QStringList &paths)
{
    m_wanted = paths;
    refresh();
}

int FolderModel::findByPrefix(const QString &prefix) const
{
    const QString needle = searchtext::fold(prefix);
    const int start = currentIndex();
    // Tek harfte sıradaki, uzun yazılışta (hızlı yazma) bulunduğu yerden
    const int offset = prefix.size() == 1 ? 1 : 0;
    for (int i = 0; i < m_entries.size(); ++i) {
        const int row = int((std::max(0, start) + (start < 0 ? 0 : offset) + i) % m_entries.size());
        if (searchtext::fold(m_entries.at(row).name).startsWith(needle))
            return row;
    }
    return -1;
}
