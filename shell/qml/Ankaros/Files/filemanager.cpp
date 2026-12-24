#include "filemanager.h"

#include "../System/launchrequest.h"
#include "archives.h"
#include "fileoperations.h"
#include "filetypes.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMimeData>
#include <QProcess>
#include <QSet>
#include <QStorageInfo>
#include <QUrl>

namespace {

// Bundan kısa süren işlerin ilerlemesi gösterilmez
constexpr int quietTime = 400;
constexpr int progressInterval = 100;
// Belleklerin bağlandığı klasör (system/disks)
const QString mediaFolder = QStringLiteral("/run/media");
const QString copiedFiles = QStringLiteral("x-special/gnome-copied-files");

QString parentOf(const QString &path)
{
    return QFileInfo(path).absolutePath();
}

// ~/.config/user-dirs.dirs, oturum açılırken oluşturulur (masaustu-baslat)
QString userFolder(const QByteArray &key, const QString &fallback)
{
    QFile file(QDir::homePath() + QStringLiteral("/.config/user-dirs.dirs"));
    if (file.open(QIODevice::ReadOnly)) {
        const QByteArray prefix = "XDG_" + key + "_DIR=\"";
        while (!file.atEnd()) {
            QByteArray line = file.readLine().trimmed();
            if (!line.startsWith(prefix) || !line.endsWith('"'))
                continue;
            line = line.mid(prefix.size()).chopped(1);
            if (line.startsWith("$HOME"))
                return QDir::cleanPath(QDir::homePath() + QString::fromUtf8(line.mid(5)));
            if (line.startsWith('/'))
                return QDir::cleanPath(QString::fromUtf8(line));
        }
    }
    return QDir::homePath() + u'/' + fallback;
}

QVariantList appList(const QList<filetypes::App> &apps)
{
    QVariantList list;
    for (const filetypes::App &app : apps)
        list.append(
            QVariantMap{{QStringLiteral("id"), app.id}, {QStringLiteral("name"), app.name}});
    return list;
}

} // namespace

FileManager::FileManager(QObject *parent)
    : QObject(parent)
{
    const auto add = [this](const QString &label, const QString &icon, const QString &path) {
        m_places.append(QVariantMap{{QStringLiteral("label"), label},
                                    {QStringLiteral("icon"), icon},
                                    {QStringLiteral("path"), path}});
    };
    add(tr("Ev"), QStringLiteral("home"), home());
    add(tr("Masaüstü"), QStringLiteral("monitor"), desktop());
    add(tr("Belgeler"), QStringLiteral("document"),
        userFolder("DOCUMENTS", QStringLiteral("Belgeler")));
    add(tr("İndirilenler"), QStringLiteral("download"),
        userFolder("DOWNLOAD", QStringLiteral("İndirilenler")));
    add(tr("Resimler"), QStringLiteral("image"),
        userFolder("PICTURES", QStringLiteral("Resimler")));
    add(tr("Müzik"), QStringLiteral("music"), userFolder("MUSIC", QStringLiteral("Müzik")));
    add(tr("Videolar"), QStringLiteral("video"), userFolder("VIDEOS", QStringLiteral("Videolar")));
}

FileManager::~FileManager()
{
    m_cancelled = true;
    m_closing = true;
    if (m_thread)
        m_thread->wait();
    for (QThread *thread : std::as_const(m_measuring))
        thread->wait();
}

QString FileManager::home() const
{
    return QDir::homePath();
}

QString FileManager::desktop() const
{
    static const QString path = userFolder("DESKTOP", QStringLiteral("Masaüstü"));
    return path;
}

QString FileManager::trashPath() const
{
    return fileoperations::trashFolder();
}

QVariantList FileManager::breadcrumbs(const QString &path) const
{
    QVariantList parts;
    const auto prepend = [&parts](const QString &label, const QString &target) {
        parts.prepend(
            QVariantMap{{QStringLiteral("label"), label}, {QStringLiteral("path"), target}});
    };
    if (path == trashPath()) {
        prepend(tr("Çöp kutusu"), path);
        return parts;
    }
    for (QString current = path;; current = parentOf(current)) {
        if (current == home()) {
            prepend(tr("Ev"), current);
            break;
        }
        // Takılı bellek kendi adıyla başlar, bağlandığı klasör gösterilmez
        if (parentOf(current) == mediaFolder) {
            prepend(QFileInfo(current).fileName(), current);
            break;
        }
        if (current == QLatin1String("/") || current.isEmpty()) {
            prepend(tr("Bilgisayar"), QStringLiteral("/"));
            break;
        }
        prepend(QFileInfo(current).fileName(), current);
    }
    return parts;
}

QString FileManager::freeSpace(const QString &path) const
{
    const QStorageInfo storage(path);
    return storage.isValid() ? tr("%1 boş").arg(filetypes::size(storage.bytesAvailable()))
                             : QString();
}

QVariantMap FileManager::details(const QString &path) const
{
    const QFileInfo file(path);
    const QString folder = parentOf(path);
    QString location = folder;
    if (location == home() || location.startsWith(home() + u'/'))
        location = tr("Ev") + location.mid(home().size());
    else if (location.startsWith(mediaFolder + u'/'))
        location = location.mid(mediaFolder.size() + 1);
    return {{QStringLiteral("path"), path},
            {QStringLiteral("name"), file.fileName()},
            {QStringLiteral("icon"), filetypes::icon(file)},
            {QStringLiteral("type"), filetypes::description(file)},
            {QStringLiteral("folder"), file.isDir()},
            {QStringLiteral("size"), file.isDir() ? QString() : filetypes::size(file.size())},
            {QStringLiteral("date"), filetypes::date(file.lastModified())},
            {QStringLiteral("location"), location}};
}

void FileManager::measure(const QString &path)
{
    QThread *thread = QThread::create([this, path] {
        const qint64 bytes = fileoperations::totalSize({path}, &m_closing);
        QMetaObject::invokeMethod(
            this, [this, path, bytes] { emit measured(path, filetypes::size(bytes)); },
            Qt::QueuedConnection);
    });
    m_measuring.append(thread);
    connect(thread, &QThread::finished, this, [this, thread] {
        m_measuring.removeAll(thread);
        thread->deleteLater();
    });
    thread->start();
}

bool FileManager::isFolder(const QString &path) const
{
    return QFileInfo(path).isDir();
}

bool FileManager::exists(const QString &path) const
{
    return fileoperations::exists(path);
}

QString FileManager::parentFolder(const QString &path) const
{
    return parentOf(path);
}

void FileManager::transfer(const QStringList &paths, const QString &folder, bool move)
{
    if (paths.isEmpty())
        return;
    if (folder == trashPath()) {
        moveToTrash(paths);
        return;
    }
    Transfer transfer;
    transfer.waiting = paths;
    transfer.folder = QDir::cleanPath(folder);
    transfer.move = move;
    m_transfers.append(transfer);
    if (m_conflict.isEmpty())
        prepareNext();
}

void FileManager::drop(const QList<QUrl> &urls, const QString &folder)
{
    QStringList paths = pathsFromUrls(urls);
    // Bir klasör seçiliyken kendi üstüne bırakılmış olabilir
    paths.removeAll(QDir::cleanPath(folder));
    if (paths.isEmpty())
        return;
    const bool copy =
        QGuiApplication::queryKeyboardModifiers().testFlag(Qt::ControlModifier) ||
        QStorageInfo(parentOf(paths.first())).device() != QStorageInfo(folder).device();
    transfer(paths, folder, !copy);
}

// Sıradaki aktarımın dosyalarını dolaşır. Çakışma bulunca sorar ve durur, resolveConflict sürdürür.
void FileManager::prepareNext()
{
    while (!m_transfers.isEmpty()) {
        Transfer &transfer = m_transfers.first();
        while (!transfer.waiting.isEmpty()) {
            const QString source = QDir::cleanPath(transfer.waiting.first());
            const QString name = QFileInfo(source).fileName();
            const QString target = transfer.folder + u'/' + name;
            const bool samePlace = parentOf(source) == transfer.folder;
            if (samePlace && transfer.move) {
                transfer.waiting.removeFirst(); // zaten orada
                continue;
            }
            // Bu aktarımda aynı ada giden başka bir dosya olabilir (farklı klasörlerden)
            const bool taken = std::any_of(transfer.items.cbegin(), transfer.items.cend(),
                                           [&](const Item &item) { return item.target == target; });
            if (samePlace || taken) {
                // Bulunduğu yere yapıştırılan dosya: sorulmadan kopyası çıkar
                transfer.items.append({source, target, false});
            } else if (fileoperations::exists(target)) {
                setConflict({{QStringLiteral("name"), name},
                             {QStringLiteral("existing"), details(target)},
                             {QStringLiteral("incoming"), details(source)}});
                return;
            } else {
                transfer.items.append({source, target, false});
            }
            transfer.waiting.removeFirst();
        }
        const Job job = {transfer.move ? Kind::Move : Kind::Copy, transfer.items};
        m_transfers.removeFirst();
        if (!job.items.isEmpty())
            enqueue(job);
    }
}

void FileManager::resolveConflict(const QString &action)
{
    if (m_conflict.isEmpty() || m_transfers.isEmpty())
        return;
    if (action == QLatin1String("cancel")) {
        m_transfers.removeFirst();
    } else {
        Transfer &transfer = m_transfers.first();
        const QString source = QDir::cleanPath(transfer.waiting.takeFirst());
        const QString target = transfer.folder + u'/' + QFileInfo(source).fileName();
        if (action != QLatin1String("skip"))
            transfer.items.append({source, target, action == QLatin1String("replace")});
    }
    setConflict({});
    prepareNext();
}

void FileManager::setConflict(const QVariantMap &conflict)
{
    m_conflict = conflict;
    emit conflictChanged();
}

void FileManager::moveToTrash(const QStringList &paths)
{
    Job job = {Kind::Trash, {}};
    for (const QString &path : paths)
        job.items.append({path, {}, false});
    enqueue(job);
}

void FileManager::restore(const QStringList &paths)
{
    Job job = {Kind::Restore, {}};
    for (const QString &path : paths)
        job.items.append({path, {}, false});
    enqueue(job);
}

void FileManager::deleteForever(const QStringList &paths)
{
    Job job = {Kind::Delete, {}};
    for (const QString &path : paths)
        job.items.append({path, {}, false});
    enqueue(job);
}

void FileManager::emptyTrash()
{
    QStringList paths;
    for (const fileoperations::TrashEntry &entry : fileoperations::trashEntries())
        paths.append(entry.path);
    deleteForever(paths);
}

void FileManager::enqueue(Job job)
{
    if (job.items.isEmpty())
        return;
    m_queue.append(std::move(job));
    startNext();
}

QString FileManager::title(const Job &job)
{
    const int count = int(job.items.size());
    switch (job.kind) {
    case Kind::Copy:
        return tr("%1 öğe kopyalanıyor").arg(count);
    case Kind::Move:
        return tr("%1 öğe taşınıyor").arg(count);
    case Kind::Trash:
        return tr("%1 öğe çöp kutusuna taşınıyor").arg(count);
    case Kind::Restore:
        return tr("%1 öğe geri yükleniyor").arg(count);
    case Kind::Delete:
        return tr("%1 öğe siliniyor").arg(count);
    case Kind::Extract:
        return tr("%1 çıkarılıyor").arg(QFileInfo(job.items.first().source).fileName());
    case Kind::Compress:
        return count == 1
                   ? tr("%1 sıkıştırılıyor").arg(QFileInfo(job.items.first().source).fileName())
                   : tr("%1 öğe sıkıştırılıyor").arg(count);
    }
    return {};
}

void FileManager::startNext()
{
    if (m_thread || m_queue.isEmpty())
        return;
    const Job job = m_queue.takeFirst();
    m_cancelled = false;
    m_thread = QThread::create([this, job] { run(job); });
    connect(m_thread, &QThread::finished, this, [this] {
        m_thread->deleteLater();
        m_thread = nullptr;
        if (!m_job.isEmpty()) {
            m_job.clear();
            emit jobChanged();
        }
        startNext();
    });
    m_thread->start();
}

// İş parçacığında çalışır: üyelere yalnızca invokeMethod ile dokunur (m_cancelled hariç)
void FileManager::run(const Job &job)
{
    using namespace fileoperations;
    QElapsedTimer clock;
    clock.start();
    qint64 lastReport = quietTime - progressInterval;
    qint64 total = 0;
    qint64 done = 0;
    const auto report = [&](int percent) {
        if (clock.elapsed() - lastReport < progressInterval)
            return;
        lastReport = clock.elapsed();
        QMetaObject::invokeMethod(
            this,
            [this, text = title(job), percent] {
                m_job = {{QStringLiteral("title"), text}, {QStringLiteral("percent"), percent}};
                emit jobChanged();
            },
            Qt::QueuedConnection);
    };

    if (job.kind == Kind::Copy || job.kind == Kind::Move) {
        QStringList sources;
        for (const Item &item : job.items)
            sources.append(item.source);
        // Taşımada bayt sayısı yalnızca başka bir diske taşınırken anlamlıdır
        const QStorageInfo target(QFileInfo(job.items.first().target).absolutePath());
        const QStorageInfo source(QFileInfo(job.items.first().source).absolutePath());
        if (job.kind == Kind::Copy || target.device() != source.device()) {
            total = totalSize(sources, &m_cancelled);
            if (total > target.bytesAvailable()) {
                QMetaObject::invokeMethod(
                    this,
                    [this, need = filetypes::size(total),
                     free = filetypes::size(target.bytesAvailable())] {
                        emit failed(tr("Yer yetmiyor: %1 gerekiyor, %2 boş.").arg(need, free));
                    },
                    Qt::QueuedConnection);
                return;
            }
        }
    }

    if (job.kind == Kind::Extract || job.kind == Kind::Compress) {
        QStringList sources;
        for (const Item &item : job.items)
            sources.append(item.source);
        total = totalSize(sources, &m_cancelled);
    }

    Context context;
    context.cancelled = &m_cancelled;
    context.advanced = [&](qint64 bytes) {
        done += bytes;
        report(total > 0 ? int(qMin<qint64>(100, done * 100 / total)) : -1);
    };

    QStringList results;
    QStringList errors;
    int index = 0;
    if (job.kind == Kind::Compress) {
        QStringList sources;
        for (const Item &item : job.items)
            sources.append(item.source);
        const archives::Result zip =
            archives::compress(sources, parentOf(sources.first()), context);
        if (zip.error.isEmpty())
            results.append(zip.path);
        else if (!m_cancelled)
            errors.append(zip.error);
    }
    for (const Item &item : job.kind == Kind::Compress ? QList<Item>() : job.items) {
        if (m_cancelled)
            break;
        if (total == 0)
            report(int(index * 100 / job.items.size()));
        ++index;
        QString error;
        QString result;
        switch (job.kind) {
        case Kind::Copy:
        case Kind::Move: {
            const QString folder = QFileInfo(item.target).absolutePath();
            QString target = item.target;
            // Eskisi silinmez, çöp kutusuna gider. Önce yenisi yazılır: kopya yarım kalırsa eskisi
            // yerinde durur.
            const bool replace = item.replace && fileoperations::exists(target);
            if (replace && (isInside(item.source, target) || isInside(target, item.source))) {
                error = tr("“%1” kendisiyle değiştirilemez.").arg(QFileInfo(target).fileName());
                break;
            }
            target = folder + u'/' + freeName(folder, QFileInfo(target).fileName());
            error = job.kind == Kind::Copy ? copy(item.source, target, context)
                                           : fileoperations::move(item.source, target, context);
            if (error.isEmpty() && replace) {
                error = fileoperations::moveToTrash(item.target);
                if (error.isEmpty())
                    error = fileoperations::move(target, item.target);
                if (error.isEmpty())
                    target = item.target;
            }
            result = target;
            break;
        }
        case Kind::Trash:
            error = fileoperations::moveToTrash(item.source, context);
            break;
        case Kind::Restore:
            error = fileoperations::restore(item.source, &result);
            break;
        case Kind::Delete:
            error = isInside(item.source, trashFolder()) ? removeFromTrash(item.source)
                                                         : remove(item.source);
            break;
        case Kind::Extract: {
            const archives::Result extracted =
                archives::extract(item.source, parentOf(item.source), job.password, context);
            result = extracted.path;
            if (extracted.locked)
                QMetaObject::invokeMethod(
                    this,
                    [this, path = item.source, wrong = !job.password.isEmpty()] {
                        emit passwordNeeded(path, wrong);
                    },
                    Qt::QueuedConnection);
            else
                error = extracted.error;
            break;
        }
        case Kind::Compress:
            break; // yukarıda, hepsi tek dosyaya
        }
        if (error.isEmpty() && !result.isEmpty())
            results.append(result);
        else if (!error.isEmpty() && !m_cancelled)
            errors.append(error);
    }
    QMetaObject::invokeMethod(
        this,
        [this, results, errors] {
            emit finished(results);
            if (errors.size() == 1)
                emit failed(errors.first());
            else if (!errors.isEmpty())
                emit failed(
                    tr("%1 öğede hata oldu. İlki: %2").arg(errors.size()).arg(errors.first()));
        },
        Qt::QueuedConnection);
}

void FileManager::cancelJob()
{
    m_cancelled = true;
}

QString FileManager::newFolder(const QString &folder)
{
    const QString path = folder + u'/' + fileoperations::freeName(folder, tr("Yeni klasör"));
    if (QDir().mkdir(path))
        return path;
    emit failed(tr("Burada klasör oluşturulamıyor."));
    return {};
}

QString FileManager::newTextFile(const QString &folder)
{
    const QString path = folder + u'/' + fileoperations::freeName(folder, tr("Yeni metin.txt"));
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        return path;
    emit failed(tr("Burada dosya oluşturulamıyor."));
    return {};
}

QString FileManager::rename(const QString &path, const QString &name)
{
    const QString clean = name.trimmed();
    if (clean == QFileInfo(path).fileName())
        return path;
    const QString target = parentOf(path) + u'/' + clean;
    QString error = fileoperations::nameError(clean);
    if (error.isEmpty() && fileoperations::exists(target)) {
        // Harf büyüklüğünü ayırmayan bir dosya sisteminde (FAT, Mac) yalnızca harfi değişmiş
        // olabilir
        const QFileInfo before(path);
        if (before != QFileInfo(target) ||
            clean.compare(before.fileName(), Qt::CaseInsensitive) != 0)
            error = tr("“%1” adında bir dosya zaten var.").arg(clean);
        else if (!QFile::rename(path, target))
            error = tr("Yeniden adlandırılamadı.");
    } else if (error.isEmpty()) {
        error = fileoperations::move(path, target);
    }
    if (error.isEmpty())
        return target;
    emit failed(error);
    return {};
}

QStringList FileManager::openCommand(const QString &path)
{
    if (!QFileInfo::exists(path)) {
        emit failed(tr("Dosya artık yerinde değil."));
        return {};
    }
    if (isArchive(path) && !filetypes::hasChosenOpener(path)) {
        extract(path);
        return {};
    }
    const QStringList command = filetypes::openCommand(path);
    if (command.isEmpty())
        emit openerMissing(path);
    return command;
}

QVariantList FileManager::openers(const QString &path) const
{
    return appList(filetypes::openers(path));
}

QStringList FileManager::openWith(const QString &path, const QString &appId, bool remember)
{
    if (remember && !filetypes::setDefaultOpener(path, appId))
        emit failed(tr("Seçim kaydedilemedi."));
    for (const filetypes::App &app : filetypes::openers(path)) {
        if (app.id == appId)
            return filetypes::openCommand(app, path);
    }
    return {};
}

QStringList FileManager::suggestedApps(const QString &path) const
{
    const filetypes::Category *category = filetypes::categoryOf(path);
    if (category)
        return category->store;
    return isArchive(path) ? QStringList{QStringLiteral("file-roller")} : QStringList();
}

QString FileManager::storeQuery(const QString &path) const
{
    const filetypes::Category *category = filetypes::categoryOf(path);
    return category ? category->label : QFileInfo(path).suffix().toLower();
}

QString FileManager::typeName(const QString &path) const
{
    const QString suffix = QFileInfo(path).suffix().toUpper();
    return suffix.isEmpty() ? tr("Bu tür") : suffix;
}

bool FileManager::canOpenWith(const QString &path) const
{
    const QFileInfo file(path);
    return !file.isDir() && !filetypes::isInstaller(file);
}

QVariantList FileManager::openerCategories() const
{
    QVariantList list;
    for (const filetypes::Category &category : filetypes::categories())
        list.append(
            QVariantMap{{QStringLiteral("id"), category.id},
                        {QStringLiteral("label"), category.label},
                        {QStringLiteral("apps"), appList(filetypes::openersFor(category))}});
    return list;
}

void FileManager::setDefaultOpener(const QString &categoryId, const QString &appId)
{
    for (const filetypes::Category &category : filetypes::categories()) {
        if (category.id == categoryId && !filetypes::setDefaultOpener(category, appId))
            emit failed(tr("Seçim kaydedilemedi."));
    }
}

bool FileManager::isOnDisk(const QString &path) const
{
    return path.startsWith(mediaFolder + u'/');
}

bool FileManager::isDiskRoot(const QString &path) const
{
    return parentOf(path) == mediaFolder;
}

bool FileManager::isArchive(const QString &path) const
{
    return archives::isArchive(QFileInfo(path));
}

void FileManager::extract(const QString &path, const QString &password)
{
    enqueue({Kind::Extract, {{path, {}, false}}, password});
}

void FileManager::compress(const QStringList &paths)
{
    Job job = {Kind::Compress, {}};
    for (const QString &path : paths)
        job.items.append({path, {}, false});
    enqueue(job);
}

void FileManager::start(const QStringList &command)
{
    if (command.isEmpty() || launchrequest::send(command))
        return;
    if (!QProcess::startDetached(command.first(), command.mid(1), home()))
        emit failed(tr("Uygulama başlatılamadı."));
}

QString FileManager::uriList(const QStringList &paths) const
{
    QString text;
    for (const QString &path : paths)
        text += QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded()) + QStringLiteral("\r\n");
    return text;
}

QList<QUrl> FileManager::urls(const QStringList &paths) const
{
    QList<QUrl> urls;
    for (const QString &path : paths)
        urls.append(QUrl::fromLocalFile(path));
    return urls;
}

QStringList FileManager::pathsFromUrls(const QList<QUrl> &urls) const
{
    QStringList paths;
    for (const QUrl &url : urls) {
        if (url.isLocalFile())
            paths.append(QDir::cleanPath(url.toLocalFile()));
    }
    return paths;
}

void FileManager::copyToClipboard(const QStringList &paths, bool cut)
{
    if (paths.isEmpty())
        return;
    auto *data = new QMimeData;
    QByteArray gnome = cut ? "cut" : "copy";
    for (const QString &path : paths)
        gnome += '\n' + QUrl::fromLocalFile(path).toEncoded();
    // GTK ve Qt dosya yöneticilerinin ortak biçimi: kes mi kopyala mı ilk satırda
    data->setData(copiedFiles, gnome);
    data->setData(QStringLiteral("text/uri-list"), uriList(paths).toLatin1());
    data->setData(QStringLiteral("text/plain;charset=utf-8"), paths.join(u'\n').toUtf8());
    QGuiApplication::clipboard()->setMimeData(data);
}

bool FileManager::clipboardHasFiles() const
{
    const QMimeData *data = QGuiApplication::clipboard()->mimeData();
    return data && (data->hasFormat(copiedFiles) || data->hasUrls());
}

void FileManager::paste(const QString &folder)
{
    const QMimeData *data = QGuiApplication::clipboard()->mimeData();
    if (!data)
        return;
    bool cut = false;
    QList<QUrl> urls = data->urls();
    if (data->hasFormat(copiedFiles)) {
        const QList<QByteArray> lines = data->data(copiedFiles).split('\n');
        cut = lines.value(0).trimmed() == "cut";
        urls.clear();
        for (const QByteArray &line : lines.mid(1)) {
            if (!line.trimmed().isEmpty())
                urls.append(QUrl::fromEncoded(line.trimmed()));
        }
    }
    transfer(pathsFromUrls(urls), folder, cut);
    // Kesilen dosyalar taşındı, bir daha yapıştırılamaz
    if (cut)
        QGuiApplication::clipboard()->clear();
}
