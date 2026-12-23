#include "fileoperations.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QUuid>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

namespace fileoperations {

namespace {

constexpr qint64 bufferSize = 1024 * 1024;

QString tr(const char *text)
{
    return QCoreApplication::translate("FileOperations", text);
}

QString nameOf(const QString &path)
{
    return QFileInfo(path).fileName();
}

QString systemError(int code)
{
    switch (code) {
    case EACCES:
    case EPERM:
        return tr("Buna iznin yok.");
    case ENOSPC:
    case EDQUOT:
        return tr("Diskte yer kalmadı.");
    case EROFS:
        return tr("Disk salt okunur.");
    case ENOENT:
        return tr("Dosya artık yerinde değil.");
    case ENAMETOOLONG:
        return tr("Ad çok uzun.");
    default:
        return QString::fromLocal8Bit(std::strerror(code));
    }
}

QString failure(const QString &path, int code)
{
    return tr("“%1”: %2").arg(nameOf(path), systemError(code));
}

QString cancelledText()
{
    return tr("İptal edildi.");
}

QString copyFile(const QFileInfo &source, const QString &target, const Context &context)
{
    QFile input(source.filePath());
    errno = 0;
    if (!input.open(QIODevice::ReadOnly | QIODevice::Unbuffered))
        return failure(source.filePath(), errno);
    QFile output(target);
    if (!output.open(QIODevice::WriteOnly | QIODevice::NewOnly | QIODevice::Unbuffered))
        return failure(source.filePath(), errno);
    QByteArray buffer(bufferSize, Qt::Uninitialized);
    while (true) {
        if (context.stopped())
            return cancelledText();
        const qint64 length = input.read(buffer.data(), buffer.size());
        if (length < 0)
            return failure(source.filePath(), errno);
        if (length == 0)
            break;
        for (qint64 written = 0; written < length;) {
            const qint64 step = output.write(buffer.constData() + written, length - written);
            if (step <= 0)
                return failure(source.filePath(), errno);
            written += step;
        }
        if (context.advanced)
            context.advanced(length);
    }
    output.setPermissions(source.permissions());
    output.setFileTime(source.lastModified(), QFileDevice::FileModificationTime);
    return {};
}

QString copyTree(const QString &source, const QString &target, const Context &context)
{
    if (context.stopped())
        return cancelledText();
    struct stat info = {};
    const QByteArray encoded = QFile::encodeName(source);
    if (lstat(encoded.constData(), &info) != 0)
        return failure(source, errno);

    if (S_ISLNK(info.st_mode)) {
        // Bağlantının kendisi kopyalanır, gösterdiği dosya değil. Metin olduğu gibi korunur.
        QByteArray link(4096, '\0');
        const ssize_t length = readlink(encoded.constData(), link.data(), size_t(link.size() - 1));
        if (length < 0)
            return failure(source, errno);
        link.truncate(length);
        if (symlink(link.constData(), QFile::encodeName(target).constData()) != 0)
            return failure(source, errno);
        return {};
    }
    if (S_ISREG(info.st_mode))
        return copyFile(QFileInfo(source), target, context);
    if (!S_ISDIR(info.st_mode))
        return tr("“%1” kopyalanamaz: sıradan bir dosya değil.").arg(nameOf(source));

    if (mkdir(QFile::encodeName(target).constData(), 0700) != 0)
        return failure(source, errno);
    const QDir folder(source);
    if (!folder.isReadable())
        return failure(source, EACCES);
    const QStringList names =
        folder.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    for (const QString &name : names) {
        const QString error = copyTree(folder.filePath(name), target + u'/' + name, context);
        if (!error.isEmpty())
            return error;
    }
    // En son: salt okunur bir klasörün içine yazılamazdı
    chmod(QFile::encodeName(target).constData(), info.st_mode & 07777);
    return {};
}

QString trashRoot()
{
    const QString data = qEnvironmentVariable("XDG_DATA_HOME");
    return (data.isEmpty() ? QDir::homePath() + QStringLiteral("/.local/share") : data) +
           QStringLiteral("/Trash");
}

QString infoPath(const QString &trashedPath)
{
    return trashRoot() + QStringLiteral("/info/") + nameOf(trashedPath) +
           QStringLiteral(".trashinfo");
}

TrashEntry readEntry(const QString &trashedPath)
{
    TrashEntry entry;
    entry.path = trashedPath;
    QFile file(infoPath(trashedPath));
    if (!file.open(QIODevice::ReadOnly))
        return entry;
    while (!file.atEnd()) {
        const QByteArray line = file.readLine().trimmed();
        if (line.startsWith("Path="))
            entry.original = QFile::decodeName(QByteArray::fromPercentEncoding(line.mid(5)));
        else if (line.startsWith("DeletionDate="))
            entry.deleted = QDateTime::fromString(QString::fromLatin1(line.mid(13)), Qt::ISODate);
    }
    // Ev klasörünün çöp kutusunda yollar mutlaktır (Trash 1.0). Değilse nereye ait olduğu bilinmez.
    if (!entry.original.startsWith(u'/'))
        entry.original.clear();
    return entry;
}

} // namespace

QString nameError(const QString &name)
{
    if (name.trimmed().isEmpty())
        return tr("Ad boş olamaz.");
    if (name == QLatin1String(".") || name == QLatin1String(".."))
        return tr("Bu ad kullanılamaz.");
    if (name.contains(u'/') || name.contains(QChar::Null))
        return tr("Adda “/” olamaz.");
    if (QFile::encodeName(name).size() > 255)
        return tr("Ad çok uzun.");
    return {};
}

bool exists(const QString &path)
{
    struct stat info = {};
    return lstat(QFile::encodeName(path).constData(), &info) == 0;
}

QString freeName(const QString &folder, const QString &name)
{
    if (!exists(folder + u'/' + name))
        return name;
    // Klasör adındaki nokta uzantı değildir. ".tar.gz" gibi iki parçalı uzantılar bölünmez.
    QString base = name;
    QString suffix;
    if (!QFileInfo(folder + u'/' + name).isDir()) {
        qsizetype dot = name.lastIndexOf(u'.');
        if (dot > 4 && QStringView(name).left(dot).endsWith(QLatin1String(".tar")))
            dot -= 4;
        if (dot > 0) {
            base = name.left(dot);
            suffix = name.mid(dot);
        }
    }
    for (int i = 2;; ++i) {
        const QString candidate = QStringLiteral("%1 %2%3").arg(base, QString::number(i), suffix);
        if (!exists(folder + u'/' + candidate))
            return candidate;
    }
}

bool isInside(const QString &path, const QString &folder)
{
    // Var olan en yakın üst klasörün gerçek yolu: sembolik bağlantılar üzerinden de anlaşılsın
    const auto real = [](const QString &value) {
        const QString canonical = QFileInfo(value).canonicalFilePath();
        return canonical.isEmpty() ? QDir::cleanPath(value) : canonical;
    };
    const QString inner = real(path);
    const QString outer = real(folder);
    return inner == outer || inner.startsWith(outer.endsWith(u'/') ? outer : outer + u'/');
}

qint64 totalSize(const QStringList &paths, const std::atomic<bool> *cancelled)
{
    qint64 total = 0;
    for (const QString &path : paths) {
        const QFileInfo info(path);
        if (info.isSymLink())
            continue;
        if (!info.isDir()) {
            total += info.size();
            continue;
        }
        QDirIterator iterator(path,
                              QDir::Files | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                              QDirIterator::Subdirectories);
        while (iterator.hasNext() && !(cancelled && cancelled->load())) {
            iterator.next();
            if (!iterator.fileInfo().isSymLink())
                total += iterator.fileInfo().size();
        }
    }
    return total;
}

QString copy(const QString &source, const QString &target, const Context &context)
{
    const QFileInfo targetInfo(target);
    if (!QFileInfo(source).isSymLink() && QFileInfo(source).isDir() &&
        isInside(targetInfo.absolutePath(), source))
        return tr("“%1” kendi içine kopyalanamaz.").arg(nameOf(source));
    const QString partial = targetInfo.absolutePath() + QStringLiteral("/.ankaros-") +
                            QUuid::createUuid().toString(QUuid::Id128);
    QString error = copyTree(source, partial, context);
    if (error.isEmpty() && exists(target))
        error = failure(target, EEXIST);
    if (error.isEmpty() && std::rename(QFile::encodeName(partial).constData(),
                                       QFile::encodeName(target).constData()) != 0)
        error = failure(source, errno);
    if (!error.isEmpty())
        remove(partial);
    return error;
}

QString move(const QString &source, const QString &target, const Context &context)
{
    if (!QFileInfo(source).isSymLink() && QFileInfo(source).isDir() &&
        isInside(QFileInfo(target).absolutePath(), source))
        return tr("“%1” kendi içine taşınamaz.").arg(nameOf(source));
    if (exists(target))
        return failure(target, EEXIST);
    if (std::rename(QFile::encodeName(source).constData(), QFile::encodeName(target).constData()) ==
        0)
        return {};
    if (errno != EXDEV)
        return failure(source, errno);
    const QString error = copy(source, target, context);
    return error.isEmpty() ? remove(source) : error;
}

QString remove(const QString &path)
{
    const QFileInfo info(path);
    if (!info.isSymLink() && info.isDir()) {
        QDir folder(path);
        const QStringList names =
            folder.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        if (!names.isEmpty())
            chmod(QFile::encodeName(path).constData(), 0700);
        for (const QString &name : names) {
            const QString error = remove(folder.filePath(name));
            if (!error.isEmpty())
                return error;
        }
        return rmdir(QFile::encodeName(path).constData()) == 0 ? QString() : failure(path, errno);
    }
    return unlink(QFile::encodeName(path).constData()) == 0 ? QString() : failure(path, errno);
}

QString trashFolder()
{
    return trashRoot() + QStringLiteral("/files");
}

QString moveToTrash(const QString &path, const Context &context)
{
    if (!exists(path))
        return failure(path, ENOENT);
    if (isInside(trashRoot(), path))
        return tr("“%1” çöp kutusuna taşınamaz.").arg(nameOf(path));
    const QString files = trashFolder();
    const QString info = trashRoot() + QStringLiteral("/info");
    for (const QString &folder : {files, info}) {
        if (!QDir().mkpath(folder))
            return failure(folder, EACCES);
    }
    chmod(QFile::encodeName(trashRoot()).constData(), 0700);

    // Önce kayıt yazılır (Trash 1.0): dosya asla kayıtsız kalmaz. NewOnly aynı anda silen iki
    // programın aynı adı almasını engeller.
    QString name = nameOf(path);
    QFile record;
    for (int attempt = 0;; ++attempt) {
        name = freeName(files, name);
        record.setFileName(info + u'/' + name + QStringLiteral(".trashinfo"));
        errno = 0;
        if (record.open(QIODevice::WriteOnly | QIODevice::NewOnly))
            break;
        if (errno != EEXIST || attempt > 1000)
            return failure(path, errno);
        // Dosyası olmayan eski bir kayıt
        name = QStringLiteral("%1 %2").arg(nameOf(path), QString::number(attempt + 2));
    }
    const QByteArray original =
        QFile::encodeName(QFileInfo(path).absoluteFilePath()).toPercentEncoding("/");
    record.write(
        "[Trash Info]\nPath=" + original + "\nDeletionDate=" +
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss")).toLatin1() +
        "\n");
    record.close();
    QString error = record.error() == QFileDevice::NoError ? QString() : failure(path, ENOSPC);
    if (error.isEmpty())
        error = move(path, files + u'/' + name, context);
    if (!error.isEmpty() && !exists(files + u'/' + name))
        record.remove();
    return error;
}

QList<TrashEntry> trashEntries()
{
    QList<TrashEntry> entries;
    const QDir folder(trashFolder());
    for (const QString &name :
         folder.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot))
        entries.append(readEntry(folder.filePath(name)));
    return entries;
}

QString restore(const QString &trashedPath, QString *restored)
{
    const TrashEntry entry = readEntry(trashedPath);
    if (entry.original.isEmpty())
        return tr("“%1” nereden silindiği bilinmediği için geri yüklenemiyor.")
            .arg(nameOf(trashedPath));
    const QFileInfo target(entry.original);
    if (!QDir().mkpath(target.absolutePath()))
        return failure(entry.original, EACCES);
    const QString path =
        target.absolutePath() + u'/' + freeName(target.absolutePath(), target.fileName());
    const QString error = move(trashedPath, path);
    if (!error.isEmpty())
        return error;
    QFile::remove(infoPath(trashedPath));
    if (restored)
        *restored = path;
    return {};
}

QString removeFromTrash(const QString &trashedPath)
{
    const QString error = remove(trashedPath);
    if (error.isEmpty())
        QFile::remove(infoPath(trashedPath));
    return error;
}

} // namespace fileoperations
