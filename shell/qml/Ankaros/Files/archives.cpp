#include "archives.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSet>
#include <QStringDecoder>
#include <QUuid>

#include <archive.h>
#include <archive_entry.h>
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>

namespace archives {

namespace {

constexpr size_t blockSize = 256 * 1024;

QString tr(const char *text)
{
    return QCoreApplication::translate("Archives", text);
}

struct ReadCloser
{
    void operator()(archive *handle) const { archive_read_free(handle); }
};
struct WriteCloser
{
    void operator()(archive *handle) const { archive_write_free(handle); }
};
struct EntryCloser
{
    void operator()(archive_entry *entry) const { archive_entry_free(entry); }
};
using Reader = std::unique_ptr<archive, ReadCloser>;
using Writer = std::unique_ptr<archive, WriteCloser>;
using Entry = std::unique_ptr<archive_entry, EntryCloser>;

QString cancelledText()
{
    return tr("İptal edildi.");
}

QString writeError(int code)
{
    switch (code) {
    case ENOSPC:
    case EDQUOT:
        return tr("Diskte yer kalmadı.");
    case EACCES:
    case EPERM:
        return tr("Buraya yazma iznin yok.");
    case EROFS:
        return tr("Disk salt okunur.");
    case EFBIG:
        return tr("Dosya bu disk için çok büyük.");
    default:
        return tr("Dosyalar yazılamadı.");
    }
}

// Sıkıştırılmış tek dosyanın (ör. "liste.csv.gz") uzantısı. tar arşivleri bunlardan değildir.
bool isSingleFile(const QFileInfo &file)
{
    static const QSet<QString> suffixes = {QStringLiteral("gz"), QStringLiteral("xz"),
                                           QStringLiteral("bz2"), QStringLiteral("zst")};
    return suffixes.contains(file.suffix().toLower()) &&
           !file.completeBaseName().endsWith(QLatin1String(".tar"), Qt::CaseInsensitive);
}

// Arşivin adı, uzantısız: "yedek.tar.gz" -> "yedek"
QString baseName(const QFileInfo &file)
{
    QString name = file.completeBaseName();
    if (name.endsWith(QLatin1String(".tar"), Qt::CaseInsensitive))
        name.chop(4);
    return name.isEmpty() ? tr("Arşiv") : name;
}

// Arşivdeki yolun güvenli hali: mutlak yollar ve ".." klasörün dışına çıkaramaz. Geçersizse boş.
QString safePath(const QString &name)
{
    QStringList parts;
    // Windows'ta yapılmış bazı zip'lerde ayırıcı ters bölüdür
    const QString path = name.contains(u'/') ? name : QString(name).replace(u'\\', u'/');
    for (const QString &part : path.split(u'/', Qt::SkipEmptyParts)) {
        if (part == QLatin1String(".."))
            return {};
        if (part != QLatin1String("."))
            parts.append(part);
    }
    return parts.join(u'/');
}

// Metin libarchive'de baytlar olarak durur. Yalnızca dönüştürülebilen bir ad (UTF-8 işaretli zip)
// _utf8 işlevinden gelir.
QString entryName(const char *raw, const char *utf8)
{
    return raw ? decodeName(raw) : utf8 ? QString::fromUtf8(utf8) : QString();
}

// Okunan dosyaları temp klasörüne yazar
class Extraction
{
public:
    Extraction(const QString &path, const QString &temp, const QString &password,
               const fileoperations::Context &context)
        : m_file(path)
        , m_temp(temp)
        , m_password(password)
        , m_context(context)
    {}

    Result run();

private:
    Result readFailure() const;
    QString writeData(archive *disk);
    void report();

    QFileInfo m_file;
    QString m_temp;
    QString m_password;
    const fileoperations::Context &m_context;
    Reader m_reader;
    bool m_encrypted = false;
    qint64 m_reported = 0;
};

void Extraction::report()
{
    const qint64 position = archive_filter_bytes(m_reader.get(), -1);
    if (m_context.advanced && position > m_reported)
        m_context.advanced(position - m_reported);
    m_reported = std::max(m_reported, position);
}

Result Extraction::readFailure() const
{
    // Şifre yalnızca zip'te sorulur, libarchive şifreli 7z ve rar'ı çözemez
    const int format = archive_format(m_reader.get()) & ARCHIVE_FORMAT_BASE_MASK;
    const bool zip = format == ARCHIVE_FORMAT_ZIP;
    if (m_encrypted && zip)
        return {m_password.isEmpty() ? tr("Arşiv şifreli.") : tr("Şifre yanlış"), {}, true};
    // Biçim tanınmadıysa sorulmaz: libarchive o durumda dizisinin dışındaki belleği okur ve
    // çökebilir
    if (m_encrypted || (format != 0 && archive_read_has_encrypted_entries(m_reader.get()) > 0))
        return {tr("Şifreli %1 arşivleri açılamıyor.").arg(m_file.suffix().toUpper()), {}, false};
    return {
        tr("“%1” açılamadı: arşiv bozuk ya da desteklenmiyor.").arg(m_file.fileName()), {}, false};
}

// Boş: tamam. "okuma": arşiv okunamadı (readFailure). Diğerleri yazma hatası.
const QString readMark = QStringLiteral("okuma");

QString Extraction::writeData(archive *disk)
{
    const void *data = nullptr;
    size_t size = 0;
    la_int64_t offset = 0;
    while (true) {
        if (m_context.stopped())
            return cancelledText();
        const int status = archive_read_data_block(m_reader.get(), &data, &size, &offset);
        if (status == ARCHIVE_EOF)
            return {};
        if (status < ARCHIVE_WARN)
            return readMark;
        if (archive_write_data_block(disk, data, size, offset) < ARCHIVE_WARN)
            return writeError(archive_errno(disk));
        report();
    }
}

Result Extraction::run()
{
    m_reader.reset(archive_read_new());
    archive_read_support_filter_all(m_reader.get());
    const bool single = isSingleFile(m_file);
    if (single)
        archive_read_support_format_raw(m_reader.get());
    else
        archive_read_support_format_all(m_reader.get());
    if (!m_password.isEmpty())
        archive_read_add_passphrase(m_reader.get(), m_password.toUtf8().constData());
    if (archive_read_open_filename(m_reader.get(), QFile::encodeName(m_file.filePath()).constData(),
                                   blockSize) != ARCHIVE_OK)
        return readFailure();

    Writer disk(archive_write_disk_new());
    // İzinler umask'e göre verilir, setuid gibi bitler alınmaz. Arşivdeki bir bağlantının içinden
    // klasörün dışına yazılamaz.
    archive_write_disk_set_options(disk.get(), ARCHIVE_EXTRACT_TIME |
                                                   ARCHIVE_EXTRACT_SECURE_SYMLINKS |
                                                   ARCHIVE_EXTRACT_SECURE_NODOTDOT);
    archive_entry *entry = nullptr;
    while (true) {
        if (m_context.stopped())
            return {cancelledText(), {}, false};
        const int status = archive_read_next_header(m_reader.get(), &entry);
        if (status == ARCHIVE_EOF)
            break;
        if (status < ARCHIVE_WARN)
            return readFailure();
        m_encrypted = archive_entry_is_data_encrypted(entry) != 0;
        if (m_encrypted && m_password.isEmpty())
            return readFailure();

        const QString name = single ? m_file.completeBaseName()
                                    : safePath(entryName(archive_entry_pathname(entry),
                                                         archive_entry_pathname_utf8(entry)));
        if (name.isEmpty())
            continue;
        const auto absolute = [this](const QString &relative) {
            return QFile::encodeName(m_temp + u'/' + relative);
        };
        const bool hardlink = archive_entry_hardlink(entry) != nullptr;
        if (hardlink) {
            const QString target = safePath(
                entryName(archive_entry_hardlink(entry), archive_entry_hardlink_utf8(entry)));
            if (target.isEmpty())
                continue;
            archive_entry_copy_hardlink(entry, absolute(target).constData());
        } else if (archive_entry_filetype(entry) != AE_IFREG &&
                   archive_entry_filetype(entry) != AE_IFDIR &&
                   archive_entry_filetype(entry) != AE_IFLNK) {
            continue; // aygıt, soket
        }
        archive_entry_copy_pathname(entry, absolute(name).constData());
        if (archive_write_header(disk.get(), entry) < ARCHIVE_WARN) {
            // FAT belleklerde bağlantı olmaz, arşivin geri kalanı çıkarılır
            if (hardlink || archive_entry_filetype(entry) == AE_IFLNK)
                continue;
            return {writeError(archive_errno(disk.get())), {}, false};
        }
        const QString error = writeData(disk.get());
        if (error == readMark)
            return readFailure();
        if (!error.isEmpty())
            return {error, {}, false};
        if (archive_write_finish_entry(disk.get()) < ARCHIVE_WARN)
            return {writeError(archive_errno(disk.get())), {}, false};
    }
    // Klasörlerin tarihleri burada yazılır
    if (archive_write_close(disk.get()) < ARCHIVE_WARN)
        return {writeError(archive_errno(disk.get())), {}, false};
    return {};
}

QString addToZip(archive *zip, archive *reader, const QString &path, const QString &name,
                 const fileoperations::Context &context)
{
    if (context.stopped())
        return cancelledText();
    const QByteArray encoded = QFile::encodeName(path);
    struct stat info = {};
    if (lstat(encoded.constData(), &info) != 0)
        return tr("“%1” okunamadı.").arg(name);
    // Aygıt, soket gibi öğeler zip'e girmez
    if (!S_ISREG(info.st_mode) && !S_ISDIR(info.st_mode) && !S_ISLNK(info.st_mode))
        return {};

    const Entry entry(archive_entry_new());
    archive_entry_copy_sourcepath(entry.get(), encoded.constData());
    if (archive_read_disk_entry_from_file(reader, entry.get(), -1, &info) < ARCHIVE_WARN)
        return tr("“%1” okunamadı.").arg(name);
    archive_entry_set_pathname_utf8(entry.get(), name.toUtf8().constData());
    int input = -1;
    if (S_ISREG(info.st_mode)) {
        input = open(encoded.constData(), O_RDONLY | O_CLOEXEC);
        if (input < 0)
            return tr("“%1” okunamadı.").arg(name);
    }
    QString error;
    if (archive_write_header(zip, entry.get()) < ARCHIVE_WARN)
        error = writeError(archive_errno(zip));
    QByteArray buffer(blockSize, Qt::Uninitialized);
    while (input >= 0 && error.isEmpty()) {
        if (context.stopped()) {
            error = cancelledText();
            break;
        }
        const ssize_t length = read(input, buffer.data(), size_t(buffer.size()));
        if (length < 0)
            error = tr("“%1” okunamadı.").arg(name);
        else if (length > 0 && archive_write_data(zip, buffer.constData(), size_t(length)) < 0)
            error = writeError(archive_errno(zip));
        if (length <= 0)
            break;
        if (context.advanced)
            context.advanced(length);
    }
    if (input >= 0)
        close(input);
    if (!error.isEmpty() || !S_ISDIR(info.st_mode))
        return error;

    const QDir folder(path);
    if (!folder.isReadable())
        return tr("“%1” okunamadı.").arg(name);
    for (const QString &child :
         folder.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)) {
        error = addToZip(zip, reader, folder.filePath(child), name + u'/' + child, context);
        if (!error.isEmpty())
            return error;
    }
    return {};
}

QString temporaryPath(const QString &folder)
{
    return folder + QStringLiteral("/.ankaros-") + QUuid::createUuid().toString(QUuid::Id128);
}

} // namespace

bool isArchive(const QFileInfo &file)
{
    static const QSet<QString> suffixes = {
        QStringLiteral("zip"), QStringLiteral("7z"),   QStringLiteral("rar"),
        QStringLiteral("tar"), QStringLiteral("gz"),   QStringLiteral("xz"),
        QStringLiteral("bz2"), QStringLiteral("zst"),  QStringLiteral("tgz"),
        QStringLiteral("txz"), QStringLiteral("tbz2"), QStringLiteral("tzst")};
    return !file.isDir() && suffixes.contains(file.suffix().toLower());
}

QString decodeName(const QByteArray &name)
{
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString text = utf8(name);
    if (!utf8.hasError())
        return text;
    static const QHash<uchar, QChar> turkish = {
        {0x80, u'Ç'}, {0x81, u'ü'}, {0x87, u'ç'}, {0x8c, u'î'}, {0x8d, u'ı'},
        {0x94, u'ö'}, {0x98, u'İ'}, {0x99, u'Ö'}, {0x9a, u'Ü'}, {0x9e, u'Ş'},
        {0x9f, u'ş'}, {0x83, u'â'}, {0x96, u'û'}, {0xa6, u'Ğ'}, {0xa7, u'ğ'}};
    QString decoded;
    for (const char c : name) {
        const auto byte = uchar(c);
        decoded += byte < 0x80 ? QChar(byte) : turkish.value(byte, u'_');
    }
    return decoded;
}

Result extract(const QString &path, const QString &folder, const QString &password,
               const fileoperations::Context &context)
{
    // Gerçek yol: libarchive yolun üstündeki sembolik bağlantıları da reddeder
    const QString target = QFileInfo(folder).canonicalFilePath();
    const QString temp = temporaryPath(target);
    if (target.isEmpty() || mkdir(QFile::encodeName(temp).constData(), 0700) != 0)
        return {writeError(target.isEmpty() ? EACCES : errno), {}, false};
    Result result = Extraction(path, temp, password, context).run();
    if (result.error.isEmpty()) {
        const QStringList names = QDir(temp).entryList(QDir::AllEntries | QDir::Hidden |
                                                       QDir::System | QDir::NoDotAndDotDot);
        if (names.isEmpty()) {
            result.error = tr("Arşiv boş.");
        } else {
            const bool one = names.size() == 1;
            const QString source = one ? temp + u'/' + names.first() : temp;
            const QString name = one ? names.first() : baseName(QFileInfo(path));
            // İstenen klasörün kendisi yazılır, gerçek yolu değil: Dosyalar onu seçecek
            result.path = QDir::cleanPath(folder) + u'/' + fileoperations::freeName(target, name);
            if (!one)
                chmod(QFile::encodeName(temp).constData(), 0755);
            result.error = fileoperations::move(source, result.path);
        }
    }
    if (fileoperations::exists(temp))
        fileoperations::remove(temp);
    if (!result.error.isEmpty())
        result.path.clear();
    return result;
}

Result compress(const QStringList &paths, const QString &folder,
                const fileoperations::Context &context)
{
    if (paths.isEmpty())
        return {};
    const QFileInfo first(paths.first());
    const QString base = paths.size() > 1 ? tr("Arşiv")
                         : first.isDir()  ? first.fileName()
                                          : first.completeBaseName();
    const QString temp = temporaryPath(folder);
    Result result;
    {
        const Writer zip(archive_write_new());
        const Reader reader(archive_read_disk_new());
        archive_read_disk_set_symlink_physical(reader.get());
        archive_write_set_format_zip(zip.get());
        // Adlar UTF-8 olarak işaretlenir, Windows da Türkçe harfleri doğru gösterir
        archive_write_set_options(zip.get(), "hdrcharset=UTF-8");
        if (archive_write_open_filename(zip.get(), QFile::encodeName(temp).constData()) !=
            ARCHIVE_OK)
            result.error = writeError(archive_errno(zip.get()));
        for (const QString &path : paths) {
            if (result.error.isEmpty())
                result.error = addToZip(zip.get(), reader.get(), QDir::cleanPath(path),
                                        QFileInfo(QDir::cleanPath(path)).fileName(), context);
        }
        if (result.error.isEmpty() && archive_write_close(zip.get()) != ARCHIVE_OK)
            result.error = writeError(archive_errno(zip.get()));
    }
    if (result.error.isEmpty()) {
        result.path =
            folder + u'/' + fileoperations::freeName(folder, base + QLatin1String(".zip"));
        result.error = fileoperations::move(temp, result.path);
    }
    if (!result.error.isEmpty()) {
        result.path.clear();
        if (fileoperations::exists(temp))
            fileoperations::remove(temp);
    }
    return result;
}

} // namespace archives
