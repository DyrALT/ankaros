#pragma once

#include <QDateTime>
#include <QFileInfo>
#include <QString>
#include <QStringList>

// Dosyanın türü, simgesi, açılacağı program ve kullanıcıya gösterilen boyut ve tarih
namespace filetypes {

// Simgenin adı (icons/<ad>.svg): folder, document, pdf, image, audio, video, archive, package,
// code, unknown
QString icon(const QFileInfo &file);
// Listede ve Özellikler'de görünen tür: "PDF belgesi", "Debian paketi"
QString description(const QFileInfo &file);
// "4,2 MB". SystemInfo gibi 1024'ün katları.
QString size(qint64 bytes);
// "Bugün 21:49", "Dün 09:40", "20 Aralık 2026"
QString date(const QDateTime &time, const QDateTime &now = QDateTime::currentDateTime());

// Türkçe küçük harf: "İ" → "i", "I" → "ı". Qt, ICU olmadan (imajda öyle) bunu yapmaz.
QString folded(const QString &text);
// Adların sırası: Türkçe alfabe, büyük/küçük harf ayrımı yok, sayılar değeriyle ("dosya 2" önce,
// "dosya 10" sonra). QCollator bunları ICU olmadan desteklemez.
int compareNames(const QString &a, const QString &b);

// Katmanlara kurulmuş, dosya açabilen bir uygulama
struct App
{
    QString id;      // .desktop dosyasının adı: "org.gnome.Papers.desktop"
    QString name;    // listedeki adı
    QString command; // dosyanın yolu sonuna eklenir
    QStringList mimeTypes;
};

// Varsayılan uygulaması Ayarlar'dan seçilen türler. Mağazadaki uygulamalar (store: magaza.tsv'deki
// kimlikler) kurulu uygulama olmayınca önerilir. preferred: kullanıcı seçmediyse önce denenenler.
struct Category
{
    QString id;
    QString label;
    QStringList mimeTypes; // ilki uygulamaların destekleyip desteklemediğine bakılan tür
    QStringList preferred;
    QStringList store;
};
const QList<Category> &categories();
// Dosyanın türü bir kategoridense o, değilse null
const Category *categoryOf(const QString &path);

// Dosyayı açabilen uygulamalar, varsayılan olan başta
QList<App> openers(const QString &path);
QList<App> openersFor(const Category &category);
// Kullanıcının bu dosya türü için seçtiği uygulama var mı ve kurulu mu
bool hasChosenOpener(const QString &path);
// Seçimler ~/.config/mimeapps.list'te durur (freedesktop.org), katmanlardaki uygulamalar da okur
bool setDefaultOpener(const QString &path, const QString &appId);
bool setDefaultOpener(const Category &category, const QString &appId);
// mimeapps.list'in [Default Applications] bölümünde türlerin uygulaması değişmiş hali
QByteArray withDefaultApp(const QByteArray &list, const QStringList &mimeTypes,
                          const QString &appId);

// Paket ya da Windows programı mı: "Birlikte aç" bunlarda sunulmaz
bool isInstaller(const QFileInfo &file);
// Dosyayı açacak komut. Paketler Paket Merkezi'yle, Windows programları Wine katmanıyla, diğerleri
// openers'ın ilkiyle açılır. Yoksa boş.
QStringList openCommand(const QString &path);
QStringList openCommand(const App &app, const QString &path);
// Bir .desktop dosyasının MimeType= satırındaki türler
QStringList desktopMimeTypes(const QByteArray &desktopFile);

} // namespace filetypes
