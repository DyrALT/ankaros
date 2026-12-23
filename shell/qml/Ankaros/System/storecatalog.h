#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

// Mağaza (Paket Merkezi › Keşfet ve ilk açılış): seçilmiş uygulamalar ve Debian deposunda arama.
// Kurma işi Packages'tadır. Arama ve bilgi okuma root istemez: kullanıcının yetkisiyle Debian
// katmanındaki apt-cache çalışır, katman kurulu değilse sonuç gelmez (docs/paket-merkezi.md).
class StoreCatalog : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Alanlar: StoreData::parseCatalog
    Q_PROPERTY(QVariantList apps READ apps CONSTANT)
    // Uygulama adından simgesinin adresine (AppImages için)
    Q_PROPERTY(QVariantMap icons READ icons CONSTANT)
    // Son aramanın depodaki sonuçları (StoreData::parseSearch)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(bool searching READ searching NOTIFY resultsChanged)
    // loadDetails ile istenen paketin bilgileri: { package, version, description, download, disk }
    Q_PROPERTY(QVariantMap details READ details NOTIFY detailsChanged)

public:
    explicit StoreCatalog(QObject *parent = nullptr);
    ~StoreCatalog() override;

    QVariantList apps() const { return m_apps; }
    QVariantMap icons() const { return m_icons; }
    QVariantList results() const { return m_results; }
    bool searching() const { return !m_search.isNull(); }
    QVariantMap details() const { return m_details; }

    // Depoda arar, önceki arama yarıda kesilir. Boş metin sonuçları temizler.
    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void loadDetails(const QVariantMap &app);
    // Kimlikten görünen ad, katalogda yoksa kimliğin kendisi (paket adı)
    Q_INVOKABLE QString nameFor(const QString &id) const;
    // Kimlikten katalogdaki uygulama, yoksa boş
    Q_INVOKABLE QVariantMap entry(const QString &id) const;
    // Kimlikleri verilen uygulamaların toplam indirme boyutu (MB)
    Q_INVOKABLE int downloadSize(const QStringList &ids, bool withLayer) const;

signals:
    void resultsChanged();
    void detailsChanged();

private:
    QProcess *run(const QStringList &command, void (StoreCatalog::*done)(const QString &output));
    void showResults(const QString &output);
    void showDetails(const QString &output);

    QVariantList m_apps;
    QVariantMap m_icons;
    QVariantList m_results;
    QVariantMap m_details;
    QString m_query;
    QString m_detailsPackage;
    QPointer<QProcess> m_search;
    QPointer<QProcess> m_detailsProcess;
};
