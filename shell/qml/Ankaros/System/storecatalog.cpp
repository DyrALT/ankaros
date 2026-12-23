#include "storecatalog.h"

#include "storedata.h"

#include <QFile>
#include <QLoggingCategory>

#include <algorithm>

Q_LOGGING_CATEGORY(lcStore, "ankaros.store")

namespace {

constexpr qsizetype maxResults = 24;
const QString resourcePath = QStringLiteral(":/qt/qml/Ankaros/System/magaza");

#ifndef Q_OS_LINUX
// Mac önizlemesinde Debian katmanı yoktur, arama ve ayrıntılar örnek çıktıyla denenir
const QString sampleSearch = QStringLiteral("gnote - note-taking program\n"
                                            "xournalpp - handwriting note-taking software\n"
                                            "zim - graphical text editor with note support\n"
                                            "tomboy-ng - note taking program\n");
const QString sampleDetails =
    QStringLiteral("Version: 48.1-2\nDescription-en: ornek\n"
                   " Simple program from the Debian archive.\n"
                   "Need to get 9,214 kB of archives.\n"
                   "After this operation, 41.2 MB of additional disk space will be used.\n");
#endif

} // namespace

StoreCatalog::StoreCatalog(QObject *parent)
    : QObject(parent)
{
    QFile file(resourcePath + QStringLiteral(".tsv"));
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcStore) << "Mağaza listesi açılamadı:" << file.errorString();
        return;
    }
    m_apps = StoreData::parseCatalog(QString::fromUtf8(file.readAll()));
    for (const QVariant &value : std::as_const(m_apps)) {
        const QVariantMap app = value.toMap();
        const QString icon = QStringLiteral("/%1.png").arg(app[QStringLiteral("id")].toString());
        if (QFile::exists(resourcePath + icon))
            m_icons.insert(app[QStringLiteral("name")].toString(),
                           QString(QStringLiteral("qrc") + resourcePath + icon));
    }
}

StoreCatalog::~StoreCatalog()
{
    for (QProcess *process : {m_search.data(), m_detailsProcess.data()}) {
        if (process)
            process->disconnect(this);
    }
}

QProcess *StoreCatalog::run(const QStringList &command,
                            void (StoreCatalog::*done)(const QString &output))
{
    auto *process = new QProcess(this);
    process->setStandardErrorFile(QProcess::nullDevice());
    connect(process, &QProcess::finished, this, [this, process, done] {
        process->deleteLater();
        (this->*done)(QString::fromUtf8(process->readAllStandardOutput()));
    });
    connect(process, &QProcess::errorOccurred, this, [this, process, done](auto error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        (this->*done)(QString());
    });
#ifdef Q_OS_LINUX
    process->start(QStringLiteral("ankaros-katman"),
                   QStringList{QStringLiteral("debian"), QStringLiteral("--"),
                               QStringLiteral("env"), QStringLiteral("LC_ALL=C")} +
                       command);
#else
    process->start(QStringLiteral("printf"),
                   {QStringLiteral("%s"),
                    command.first() == QLatin1String("apt-cache") ? sampleSearch : sampleDetails});
#endif
    return process;
}

void StoreCatalog::search(const QString &query)
{
    if (m_search) {
        m_search->disconnect(this);
        connect(m_search, &QProcess::finished, m_search, &QObject::deleteLater);
        m_search->kill();
        m_search = nullptr;
    }
    m_query = query;
    // Tek harf bütün depoyu getirirdi
    if (query.trimmed().size() < 2) {
        m_results.clear();
        emit resultsChanged();
        return;
    }
    QStringList command = {QStringLiteral("apt-cache"), QStringLiteral("search"),
                           QStringLiteral("--")};
    for (const QString &word : StoreData::searchWords(query))
        command.append(StoreData::searchPattern(word));
    m_search = run(command, &StoreCatalog::showResults);
    emit resultsChanged();
}

void StoreCatalog::showResults(const QString &output)
{
    m_search = nullptr;
    m_results = StoreData::parseSearch(output, m_query, maxResults);
    // Katalogda olanlar zaten üstte görünür
    m_results.removeIf([this](const QVariant &result) {
        return std::any_of(m_apps.cbegin(), m_apps.cend(), [&](const QVariant &app) {
            return app.toMap()[QStringLiteral("packages")].toStringList().contains(
                result.toMap()[QStringLiteral("package")].toString());
        });
    });
    emit resultsChanged();
}

void StoreCatalog::loadDetails(const QVariantMap &app)
{
    if (m_detailsProcess) {
        m_detailsProcess->disconnect(this);
        connect(m_detailsProcess, &QProcess::finished, m_detailsProcess, &QObject::deleteLater);
        m_detailsProcess->kill();
    }
    m_details.clear();
    emit detailsChanged();
    m_detailsPackage = app[QStringLiteral("package")].toString();
    // İndirme boyutu kurulumdakiyle aynı seçeneklerle hesaplanır, hiçbir şey kurulmaz
    const QString script = QStringLiteral(
        "apt-cache show --no-all-versions \"$2\"; "
        "apt-get install --print-uris -y -o Debug::NoLocking=1 \"$@\" | grep -E '^(Need|After) '");
    m_detailsProcess =
        run(QStringList{QStringLiteral("sh"), QStringLiteral("-c"), script, QStringLiteral("sh"),
                        app[QStringLiteral("repo")].toBool()
                            ? QStringLiteral("--install-recommends")
                            : QStringLiteral("--no-install-recommends")} +
                app[QStringLiteral("packages")].toStringList(),
            &StoreCatalog::showDetails);
}

void StoreCatalog::showDetails(const QString &output)
{
    m_detailsProcess = nullptr;
    m_details = StoreData::parseDetails(output);
    m_details[QStringLiteral("package")] = m_detailsPackage;
    emit detailsChanged();
}

QVariantMap StoreCatalog::entry(const QString &id) const
{
    for (const QVariant &app : m_apps) {
        if (app.toMap()[QStringLiteral("id")] == id)
            return app.toMap();
    }
    return {};
}

QString StoreCatalog::nameFor(const QString &id) const
{
    const QString name = entry(id)[QStringLiteral("name")].toString();
    return name.isEmpty() ? id : name;
}

int StoreCatalog::downloadSize(const QStringList &ids, bool withLayer) const
{
    QVariantList apps;
    for (const QString &id : ids)
        apps.append(entry(id));
    return StoreData::downloadSize(apps, withLayer);
}
