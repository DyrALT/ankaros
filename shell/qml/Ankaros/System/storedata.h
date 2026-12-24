#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

// Mağaza verisinin çözümlenmesi: seçilmiş uygulamaların listesi (magaza.tsv) ve Debian deposunun
// apt-cache çıktıları (docs/paket-merkezi.md)
namespace StoreData {

// Satırlar: { id, name, packages, package (ilk paket), kind, category, publisher, license,
// contents, firstRun ("secili", "oner", "-"), download, disk (MB), description }
QVariantList parseCatalog(const QString &text);

// `apt-cache search` çıktısından arananla eşleşen uygulamalar, en iyi eşleşme başta: { id, name,
// package, packages, kind (kısa açıklama), repo: true }. Kütüphane, geliştirme ve veri paketleri
// atlanır.
QVariantList parseSearch(const QString &output, const QString &query, qsizetype limit);

// Aranan kelimeler, ortak arama kuralıyla (searchtext.h). apt-cache düzenli ifade beklediği için
// searchPattern özel karakterleri kaçırır.
QStringList searchWords(const QString &query);
QString searchPattern(const QString &word);

// `apt-cache show` ve ardından `apt-get install --print-uris` çıktısı: { version, description,
// download, disk (MB) }
QVariantMap parseDetails(const QString &output);

// Birlikte kurulacak uygulamaların indirme boyutu (MB). Ortak kütüphaneler bir kez sayılır.
int downloadSize(const QVariantList &apps, bool withLayer);

} // namespace StoreData
