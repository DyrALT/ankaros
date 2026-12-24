#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

// Başlat panelindeki ve alt çubuktaki uygulamaların listesi. /etc/ankaros/apps.json'dan okunur
// (ANKAROS_APPS ortam değişkeniyle başka bir dosya verilebilir). ank kur ile kurulanlar
// /var/lib/ankaros/uygulamalar.json'dadır (ANKAROS_USER_APPS), dosya değişince liste güncellenir.
// Kullanıcının Windows programları /var/lib/ankaros/windows/<kullanıcı no>/uygulamalar.json'dadır
// (ANKAROS_WINDOWS_APPS, docs/windows.md). Biçim: docs/uygulama-listesi.md
class AppCatalog : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Bütün uygulamaların adları, dosyadaki sırayla
    Q_PROPERTY(QStringList names READ names NOTIFY changed)
    // Alt çubuğa sabitlenmiş uygulamalar
    Q_PROPERTY(QStringList pinned READ pinned NOTIFY changed)
    // Komutu olan, yani gerçekten açılabilen uygulamalar (dosyadaki sırayla). Başlat panelinde ve
    // alt çubukta yalnızca bunlar gösterilir, diğerleri ileride yazılacak uygulamaların yer
    // tutucusudur.
    Q_PROPERTY(QStringList launchable READ launchable NOTIFY changed)
    // Uygulama adından kendi simgesinin adresine (file:// metni). Yalnızca resmi olanlar bulunur,
    // AppIcon bunu AppImages üzerinden kullanır.
    Q_PROPERTY(QVariantMap icons READ icons NOTIFY changed)

    // Windows programlarının adları (Paket Merkezi)
    Q_PROPERTY(QStringList windowsApps READ windowsApps NOTIFY changed)

public:
    explicit AppCatalog(QObject *parent = nullptr);

    QStringList names() const { return m_names; }
    QStringList pinned() const { return m_pinned; }
    QStringList launchable() const;
    QVariantMap icons() const { return m_icons; }
    QStringList windowsApps() const { return m_windowsApps; }

    // Uygulamanın komutu. Komutu olmayan (henüz yazılmamış) uygulamalar için boş döner.
    Q_INVOKABLE QString command(const QString &name) const;
    // Wayland app_id'sine karşılık gelen uygulama adı. Listede yoksa app_id'nin kendisi döner.
    Q_INVOKABLE QString nameForAppId(const QString &appId) const;
    // Başlatılan komutun uygulaması: komutu, verilenin başıyla aynı olan (sonrası açılacak
    // dosyadır). Listede yoksa boş döner.
    Q_INVOKABLE QString nameForCommand(const QStringList &command) const;

    bool load(const QString &path);

signals:
    void changed();

private:
    void reload();
    void loadWindowsApps();

    QString m_systemPath;
    QString m_userPath;
    QString m_windowsPath;
    QFileSystemWatcher m_watcher;
    QStringList m_names;
    QStringList m_pinned;
    QStringList m_windowsApps;
    QHash<QString, QString> m_commands;
    QVariantMap m_icons;
    QHash<QString, QString> m_namesByAppId;
};
