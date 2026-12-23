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

// Dosyayı açacak komut. Paketler Paket Merkezi'yle, Windows programları Wine katmanıyla, diğerleri
// katmanlara kurulmuş uygulamalardan dosyanın türünü destekleyenle açılır. Yoksa boş.
QStringList openCommand(const QString &path);
// Bir .desktop dosyasının MimeType= satırındaki türler
QStringList desktopMimeTypes(const QByteArray &desktopFile);

} // namespace filetypes
