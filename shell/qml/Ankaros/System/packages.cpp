#include "packages.h"

#include "appimagefile.h"
#include "debpackage.h"
#include "launchrequest.h"
#include "rpmpackage.h"
#include "socketrequest.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>

#include <algorithm>
#include <cerrno>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcPackages, "ankaros.packages")

namespace {

constexpr const char *socketPath = "/run/ankaros/apps.sock";
constexpr int reconnectInterval = 2000;
constexpr int unpackTimeout = 5000;
constexpr qsizetype maxControl = 8 * 1024 * 1024;

// Komutun çıktısı. Başarısızsa ya da çok uzunsa boş.
QByteArray outputOf(const QString &program, const QStringList &arguments,
                    const QByteArray &input = {})
{
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForStarted(unpackTimeout))
        return {};
    process.write(input);
    process.closeWriteChannel();
    QByteArray output;
    while (process.state() != QProcess::NotRunning || process.bytesAvailable() > 0) {
        if (process.bytesAvailable() == 0 && !process.waitForReadyRead(unpackTimeout) &&
            process.bytesAvailable() == 0)
            break;
        output += process.readAllStandardOutput();
        if (output.size() > maxControl) {
            process.kill();
            process.waitForFinished();
            return {};
        }
    }
    if (process.state() != QProcess::NotRunning)
        process.kill();
    process.waitForFinished(unpackTimeout);
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0 ? output
                                                                                   : QByteArray();
}

QByteArray readControl(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const DebPackage::Member member = DebPackage::controlMember(file);
    if (member.name == "control.tar")
        return DebPackage::controlText(member.data);
    if (member.name == "control.tar.xz")
        return DebPackage::controlText(
            outputOf(QStringLiteral("unxz"), {QStringLiteral("-c")}, member.data));
    if (member.name == "control.tar.gz")
        return DebPackage::controlText(
            outputOf(QStringLiteral("gunzip"), {QStringLiteral("-c")}, member.data));
    if (member.name == "control.tar.zst")
        // ankaros'ta zstd yok, Debian katmanı kuruluysa onun dpkg'si açar
        return outputOf(QStringLiteral("ankaros-katman"),
                        {QStringLiteral("debian"), QStringLiteral("--"), QStringLiteral("dpkg-deb"),
                         QStringLiteral("-f"), path});
    return {};
}

QString debianArchitecture()
{
    const QString architecture = QSysInfo::currentCpuArchitecture();
    return architecture == QLatin1String("x86_64") ? QStringLiteral("amd64") : architecture;
}

QString rpmArchitecture()
{
    const QString architecture = QSysInfo::currentCpuArchitecture();
    return architecture == QLatin1String("arm64") ? QStringLiteral("aarch64") : architecture;
}

bool isRpm(const QString &path)
{
    return path.endsWith(QLatin1String(".rpm"), Qt::CaseInsensitive);
}

bool isAppImage(const QString &path)
{
    return path.endsWith(QLatin1String(".appimage"), Qt::CaseInsensitive);
}

// Onay penceresinin bilgileri. any: her işlemcide çalışan paketlerin mimari adı.
QVariantMap packageInfo(const QString &path, const QString &layer, const QString &package,
                        const QString &version, const QString &maintainer, qint64 size,
                        const QString &architecture, const QString &any, const QString &expected)
{
    QString error;
    if (!architecture.isEmpty() && architecture != any && architecture != expected)
        error = QObject::tr("Bu paket %1 işlemciler için, bu bilgisayar %2")
                    .arg(architecture, expected);
    return {
        // Okunamayan paket yine denenebilir (ör. zstd'li paket, katman kurulu değil)
        {QStringLiteral("package"), package.isEmpty() ? QFileInfo(path).fileName() : package},
        {QStringLiteral("version"), version},
        // "Ad <adres>" biçiminden yalnızca ad
        {QStringLiteral("maintainer"), maintainer.section(QLatin1Char('<'), 0, 0).trimmed()},
        {QStringLiteral("size"), size},
        {QStringLiteral("layer"), layer},
        {QStringLiteral("error"), error},
    };
}

QVariantMap debInfo(const QString &path)
{
    const QHash<QString, QString> fields = DebPackage::parseControl(readControl(path));
    return packageInfo(
        path, QStringLiteral("debian"), fields.value(QStringLiteral("Package")),
        fields.value(QStringLiteral("Version")), fields.value(QStringLiteral("Maintainer")),
        fields.value(QStringLiteral("Installed-Size")).toLongLong(),
        fields.value(QStringLiteral("Architecture")), QStringLiteral("all"), debianArchitecture());
}

QVariantMap rpmInfo(const QString &path)
{
    RpmPackage::Info info;
    QFile file(path);
    if (file.open(QIODevice::ReadOnly))
        info = RpmPackage::read(file);
    const QString version =
        info.release.isEmpty() ? info.version : info.version + QLatin1Char('-') + info.release;
    return packageInfo(path, QStringLiteral("fedora"), info.name, version, info.vendor,
                       info.size / 1024, info.architecture, QStringLiteral("noarch"),
                       rpmArchitecture());
}

// AppImage'ın adı ve sürümü sıkıştırılmış bölümündedir, onay penceresinde dosya adından gösterilir
QVariantMap appImageInfo(const QString &path)
{
    AppImageFile::Info info;
    QFile file(path);
    if (file.open(QIODevice::ReadOnly))
        info = AppImageFile::read(file);
    const AppImageFile::Title title = AppImageFile::parseFileName(QFileInfo(path).fileName());
    QVariantMap result =
        packageInfo(path, QStringLiteral("debian"), title.name, title.version, QString(),
                    file.size() / 1024, info.architecture, QString(), rpmArchitecture());
    if (info.type == 0)
        result[QStringLiteral("error")] = QObject::tr("Geçerli bir AppImage değil");
    else if (info.type == 1)
        result[QStringLiteral("error")] = QObject::tr("Eski AppImage biçimi desteklenmiyor");
    return result;
}

} // namespace

Packages::Packages(QObject *parent)
    : QObject(parent)
{
    m_reconnect.setInterval(reconnectInterval);
    m_reconnect.setSingleShot(true);
    connect(&m_reconnect, &QTimer::timeout, this, &Packages::connectToService);
    connectToService();
}

Packages::~Packages()
{
    disconnectFromService();
}

void Packages::connectToService()
{
    m_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    qstrncpy(address.sun_path, socketPath, sizeof address.sun_path);
    static const QByteArray watch = "izle\n";
    if (m_fd < 0 || ::connect(m_fd, reinterpret_cast<sockaddr *>(&address), sizeof address) != 0 ||
        ::send(m_fd, watch.constData(), watch.size(), MSG_NOSIGNAL) != watch.size()) {
        disconnectFromService();
        m_reconnect.start();
        return;
    }
    m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &Packages::readUpdates);
}

void Packages::disconnectFromService()
{
    if (m_notifier) {
        m_notifier->setEnabled(false);
        m_notifier->deleteLater();
    }
    m_notifier = nullptr;
    if (m_fd >= 0)
        ::close(m_fd);
    m_fd = -1;
    m_buffer.clear();
    if (m_available) {
        m_available = false;
        m_job.clear();
        emit changed();
    }
}

void Packages::readUpdates()
{
    char chunk[4096];
    for (;;) {
        const ssize_t n = ::read(m_fd, chunk, sizeof chunk);
        if (n > 0) {
            m_buffer.append(chunk, n);
            continue;
        }
        if (n < 0 && (errno == EAGAIN || errno == EINTR))
            break;
        qCInfo(lcPackages) << "Paket servisiyle bağlantı koptu, yeniden bağlanılacak";
        disconnectFromService();
        m_reconnect.start();
        return;
    }
    // Her güncelleme tek başına "ok" satırıyla biter, son tam güncelleme kullanılır
    const QByteArray padded = '\n' + m_buffer;
    const qsizetype end = padded.lastIndexOf("\nok\n");
    if (end < 0)
        return;
    const QByteArray block = padded.left(end + 1);
    m_buffer.remove(0, end + 3);
    const qsizetype start = block.lastIndexOf("\nok\n");
    apply(QString::fromUtf8(start < 0 ? block : block.mid(start + 4)));
}

void Packages::apply(const QString &block)
{
    QVariantList apps;
    QVariantList layers;
    QVariantMap job;
    for (const QString &line : block.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QStringList fields = line.split(QLatin1Char('\t'));
        const QString type = fields.value(0);
        if (type == QLatin1String("uygulama")) {
            apps.append(
                QVariantMap{{QStringLiteral("package"), fields.value(1)},
                            {QStringLiteral("name"), fields.value(2)},
                            {QStringLiteral("layer"), fields.value(3)},
                            {QStringLiteral("layerId"), fields.value(7)},
                            {QStringLiteral("version"), fields.value(4)},
                            {QStringLiteral("size"), fields.value(5).toLongLong()},
                            {QStringLiteral("launchable"), fields.value(6) == QLatin1String("1")}});
        } else if (type == QLatin1String("katman")) {
            layers.append(
                QVariantMap{{QStringLiteral("id"), fields.value(1)},
                            {QStringLiteral("title"), fields.value(2)},
                            {QStringLiteral("installed"), fields.value(3) == QLatin1String("1")},
                            {QStringLiteral("count"), fields.value(4).toInt()},
                            {QStringLiteral("size"), fields.value(5).toLongLong()}});
        } else if (type == QLatin1String("is")) {
            job = QVariantMap{{QStringLiteral("kind"), fields.value(1)},
                              {QStringLiteral("name"), fields.value(2)},
                              {QStringLiteral("stage"), fields.value(3)},
                              {QStringLiteral("percent"), fields.value(4).toInt()},
                              {QStringLiteral("step"), fields.value(5).toInt()},
                              {QStringLiteral("total"), fields.value(6).toInt()},
                              {QStringLiteral("stoppable"), fields.value(7) == QLatin1String("1")},
                              {QStringLiteral("remaining"),
                               fields.value(8).split(QLatin1Char(','), Qt::SkipEmptyParts)}};
        }
    }
    std::sort(apps.begin(), apps.end(), [](const QVariant &a, const QVariant &b) {
        return QString::localeAwareCompare(a.toMap().value(QStringLiteral("name")).toString(),
                                           b.toMap().value(QStringLiteral("name")).toString()) < 0;
    });
    m_available = true;
    m_apps = apps;
    m_layers = layers;
    m_job = job;
    emit changed();
    if (m_pending && !m_job.isEmpty()) {
        setPending(false);
        emit started();
    }
}

void Packages::setPending(bool pending)
{
    if (pending == m_pending)
        return;
    m_pending = pending;
    emit pendingChanged();
}

QVariantList Packages::files() const
{
    const QDir home = QDir::home();
    QFileInfoList found;
    const QStringList filter = {QStringLiteral("*.deb"), QStringLiteral("*.rpm"),
                                QStringLiteral("*.AppImage"), QStringLiteral("*.exe"),
                                QStringLiteral("*.msi")};
    found += home.entryInfoList(filter, QDir::Files | QDir::Readable);
    for (const QString &folder : home.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        found += QDir(home.filePath(folder)).entryInfoList(filter, QDir::Files | QDir::Readable);
    std::sort(found.begin(), found.end(), [](const QFileInfo &a, const QFileInfo &b) {
        return a.lastModified() > b.lastModified();
    });
    QVariantList files;
    for (const QFileInfo &file : std::as_const(found))
        files.append(QVariantMap{
            {QStringLiteral("path"), file.absoluteFilePath()},
            {QStringLiteral("name"), file.fileName()},
            {QStringLiteral("folder"),
             file.absolutePath() == home.absolutePath() ? tr("Ev klasörü") : file.dir().dirName()},
            {QStringLiteral("size"), file.size() / 1024}});
    return files;
}

QVariantMap Packages::info(const QString &path) const
{
    if (isAppImage(path))
        return appImageInfo(path);
    return isRpm(path) ? rpmInfo(path) : debInfo(path);
}

void Packages::start(const QString &kind, const QString &target, const QString &title,
                     const QString &password)
{
    if (m_pending)
        return;
    if (password.isEmpty()) {
        emit refused(tr("Şifre boş olamaz"));
        return;
    }
    clearFailure();
    setPending(true);
    SocketRequest::send(
        this, socketPath, {kind, target, password},
        [this, kind, target, title](const QStringList &, const QString &error) {
            const bool wasPending = m_pending;
            setPending(false);
            if (error.isEmpty()) {
                if (wasPending)
                    emit started();
                return;
            }
            if (wasPending) {
                emit refused(error);
            } else if (error != QLatin1String("Durduruldu")) {
                m_failure = QVariantMap{{QStringLiteral("kind"), kind},
                                        {QStringLiteral("target"), target},
                                        {QStringLiteral("title"), title},
                                        {QStringLiteral("message"), error}};
                emit failureChanged();
            }
        },
        // Cevap iş bitince gelir, kurulum dakikalar sürebilir
        SocketRequest::noTimeout);
}

void Packages::stop()
{
    SocketRequest::send(this, socketPath, {QStringLiteral("durdur")},
                        [](const QStringList &, const QString &error) {
                            if (!error.isEmpty())
                                qCWarning(lcPackages) << "Durdurulamadı:" << error;
                        });
}

void Packages::clearFailure()
{
    if (m_failure.isEmpty())
        return;
    m_failure.clear();
    emit failureChanged();
}

void Packages::launch(const QString &command) const
{
    QStringList arguments = QProcess::splitCommand(command);
    if (arguments.isEmpty() || launchrequest::send(arguments))
        return;
    const QString program = arguments.takeFirst();
    if (!QProcess::startDetached(program, arguments, QDir::homePath()))
        qCWarning(lcPackages) << "Başlatılamadı:" << command;
}

bool Packages::isWindowsFile(const QString &path) const
{
    return path.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive) ||
           path.endsWith(QLatin1String(".msi"), Qt::CaseInsensitive);
}

void Packages::openWindowsFile(const QString &path) const
{
    if (!QProcess::startDetached(QStringLiteral("ankaros-windows"), {path}, QDir::homePath()))
        qCWarning(lcPackages) << "Başlatılamadı:" << path;
}

void Packages::removeWindowsApps() const
{
    if (!QProcess::startDetached(QStringLiteral("ankaros-windows"), {QStringLiteral("--kaldir")},
                                 QDir::homePath()))
        qCWarning(lcPackages) << "Kaldırma penceresi açılamadı";
}
