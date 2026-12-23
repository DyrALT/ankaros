#pragma once

#include "fileoperations.h"

#include <QByteArray>
#include <QFileInfo>
#include <QString>
#include <QStringList>

// Arşivleri çıkarma ve zip oluşturma (docs/dosyalar.md, "Arşivler"). libarchive kullanır: zip, 7z,
// rar, tar ve sıkıştırılmış tek dosyalar. fileoperations gibi arayüz ve iş parçacığı içermez.
namespace archives {

struct Result
{
    QString error;       // başarılıysa boş
    QString path;        // oluşan dosya ya da klasör
    bool locked = false; // şifre gerekiyor ya da verilen şifre yanlış
};

// Uzantısı çıkarılabilen bir arşivinki mi
bool isArchive(const QFileInfo &file);

// Arşivi folder'a çıkarır. İçinde tek bir öğe varsa o öğe, birden çok öğe varsa arşivin adını
// taşıyan bir klasör oluşur. Önce gizli bir klasöre çıkarılır, yarım kalan iş görünmez. Arşivdeki
// yollar klasörün dışına çıkamaz. context.advanced, arşivden okunan bayt sayısıyla çağrılır.
Result extract(const QString &path, const QString &folder, const QString &password = {},
               const fileoperations::Context &context = {});

// Dosyalardan folder'da bir zip oluşturur. Tek öğede onun adını, birden çoğunda "Arşiv" adını alır.
Result compress(const QStringList &paths, const QString &folder,
                const fileoperations::Context &context = {});

// Arşivdeki ad: UTF-8 değilse eski Windows ve DOS arşivlerindeki Türkçe kod sayfası (857) sayılır
QString decodeName(const QByteArray &name);

} // namespace archives
