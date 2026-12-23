#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QThread>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <memory>

// Dosya işlemlerinin QML arayüzü: kopyalama, taşıma, çöp kutusu, açma, pano (docs/dosyalar.md).
// Uzun işler sırayla bir iş parçacığında yapılır. Aynı adlı dosyalar iş başlamadan sorulur
// (conflict, resolveConflict).
class FileManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString home READ home CONSTANT)
    Q_PROPERTY(QString desktop READ desktop CONSTANT)
    Q_PROPERTY(QString trashPath READ trashPath CONSTANT)
    // Kenar çubuğundaki klasörler: { label, icon, path }
    Q_PROPERTY(QVariantList places READ places CONSTANT)
    // Süren iş: { title, percent }, yoksa boş. Kısa işler görünmez.
    Q_PROPERTY(QVariantMap job READ job NOTIFY jobChanged)
    // Sorulan çakışma: { name, existing, incoming } (ikisi de details gibi), yoksa boş
    Q_PROPERTY(QVariantMap conflict READ conflict NOTIFY conflictChanged)

public:
    explicit FileManager(QObject *parent = nullptr);
    ~FileManager() override;

    QString home() const;
    QString desktop() const;
    QString trashPath() const;
    QVariantList places() const { return m_places; }
    QVariantMap job() const { return m_job; }
    QVariantMap conflict() const { return m_conflict; }

    // Yolun parçaları: { label, path }. Ev klasörünün içindekiler "Ev"den başlar.
    Q_INVOKABLE QVariantList breadcrumbs(const QString &path) const;
    // "10,6 GB boş"
    Q_INVOKABLE QString freeSpace(const QString &path) const;
    // { name, icon, type, folder, size, date, location }. Klasörün boyutu detailsReady ile gelir.
    Q_INVOKABLE QVariantMap details(const QString &path) const;
    Q_INVOKABLE void measure(const QString &path);
    Q_INVOKABLE bool isFolder(const QString &path) const;
    Q_INVOKABLE bool exists(const QString &path) const;
    Q_INVOKABLE QString parentFolder(const QString &path) const;

    // Dosyaları folder'a kopyalar ya da taşır
    Q_INVOKABLE void transfer(const QStringList &paths, const QString &folder, bool move);
    // Bırakılan dosyalar: aynı diskteyse taşınır, başka diskteyse ya da Ctrl basılıysa kopyalanır
    Q_INVOKABLE QList<QUrl> urls(const QStringList &paths) const;
    Q_INVOKABLE void drop(const QList<QUrl> &urls, const QString &folder);
    // skip, both (yeni ad), replace (eskisi çöp kutusuna gider), cancel
    Q_INVOKABLE void resolveConflict(const QString &action);
    Q_INVOKABLE void moveToTrash(const QStringList &paths);
    Q_INVOKABLE void restore(const QStringList &paths);
    Q_INVOKABLE void deleteForever(const QStringList &paths);
    Q_INVOKABLE void emptyTrash();
    Q_INVOKABLE void cancelJob();

    // Oluşturulan ya da yeni adını alan dosyanın yolu, başarısızsa boş (failed gönderilir)
    Q_INVOKABLE QString newFolder(const QString &folder);
    Q_INVOKABLE QString newTextFile(const QString &folder);
    Q_INVOKABLE QString rename(const QString &path, const QString &name);

    // Açacak komut. Arşivse (ve kullanıcı ona uygulama seçmediyse) bulunduğu klasöre çıkarılır,
    // açacak uygulama yoksa openerMissing gönderilir, ikisinde de boş döner. start komutu
    // çalıştırır.
    Q_INVOKABLE QStringList openCommand(const QString &path);
    // Dosyayı açabilen uygulamalar, varsayılan başta: { id, name }
    Q_INVOKABLE QVariantList openers(const QString &path) const;
    // Seçilen uygulamanın komutu. remember: tür artık hep bununla açılır.
    Q_INVOKABLE QStringList openWith(const QString &path, const QString &appId, bool remember);
    // Bu dosya türü için önerilen mağaza uygulamalarının kimlikleri
    Q_INVOKABLE QStringList suggestedApps(const QString &path) const;
    // Mağazada aranacak metin: türün adı, bilinmiyorsa uzantı
    Q_INVOKABLE QString storeQuery(const QString &path) const;
    // "%1 dosyalarını hep bununla aç" için: "PDF"
    Q_INVOKABLE QString typeName(const QString &path) const;
    // "Birlikte aç" sunulsun mu (klasör, paket ve Windows programlarında hayır)
    Q_INVOKABLE bool canOpenWith(const QString &path) const;
    // Ayarlar › Varsayılan uygulamalar: { id, label, apps ({ id, name }, varsayılan başta) }
    Q_INVOKABLE QVariantList openerCategories() const;
    Q_INVOKABLE void setDefaultOpener(const QString &categoryId, const QString &appId);

    // Yol bir USB bellekte mi, belleğin kök klasörü mü
    Q_INVOKABLE bool isOnDisk(const QString &path) const;
    Q_INVOKABLE bool isDiskRoot(const QString &path) const;
    Q_INVOKABLE bool isArchive(const QString &path) const;
    // Arşivi bulunduğu klasöre çıkarır. Şifreliyse passwordNeeded gelir, şifreyle yeniden çağrılır.
    Q_INVOKABLE void extract(const QString &path, const QString &password = {});
    // Dosyalardan yanlarına bir zip oluşturur
    Q_INVOKABLE void compress(const QStringList &paths);

    Q_INVOKABLE void start(const QStringList &command);

    // Pano. Compositor'da pano farklıdır, orada kendi verisi kullanılır (clipboardData).
    Q_INVOKABLE void copyToClipboard(const QStringList &paths, bool cut);
    Q_INVOKABLE bool clipboardHasFiles() const;
    Q_INVOKABLE void paste(const QString &folder);
    // Sürüklenen ya da kopyalanan dosyaların text/uri-list verisi ve tersi
    Q_INVOKABLE QString uriList(const QStringList &paths) const;
    Q_INVOKABLE QStringList pathsFromUrls(const QList<QUrl> &urls) const;

signals:
    void jobChanged();
    void conflictChanged();
    void failed(const QString &message);
    void openerMissing(const QString &path);
    // wrong: verilen şifre yanlıştı
    void passwordNeeded(const QString &path, bool wrong);
    // İş bitti, oluşan dosyalar seçilsin
    void finished(const QStringList &paths);
    void measured(const QString &path, const QString &size);

private:
    struct Item
    {
        QString source;
        QString target;
        bool replace = false;
    };
    enum class Kind
    {
        Copy,
        Move,
        Trash,
        Restore,
        Delete,
        Extract,
        Compress
    };
    struct Job
    {
        Kind kind;
        QList<Item> items;
        QString password = {}; // Extract
    };

    void prepareNext();
    void enqueue(Job job);
    void startNext();
    void run(const Job &job);
    void setConflict(const QVariantMap &conflict);
    static QString title(const Job &job);

    QVariantList m_places;
    QVariantMap m_job;
    QVariantMap m_conflict;

    // Hazırlanan aktarım: çakışması sorulmamış dosyalar ve kararlaştırılmış olanlar
    struct Transfer
    {
        QStringList waiting;
        QString folder;
        bool move = false;
        QList<Item> items;
    };
    QList<Transfer> m_transfers;
    QList<Job> m_queue;
    QThread *m_thread = nullptr;
    std::atomic<bool> m_cancelled = false;
    QList<QThread *> m_measuring;
    std::atomic<bool> m_closing = false;
};
