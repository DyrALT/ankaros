#pragma once

#include <QIODevice>
#include <QString>

// .rpm dosyasının başlığındaki bilgiler (Paket Merkezi'nin onay penceresi). Dosya güvenilmez kabul
// edilir: yalnızca başlık okunur, sayılar ve boyutlar sınırlıdır. Kurulumu ankaros-apps yapar.
namespace RpmPackage {

struct Info
{
    QString name; // boşsa dosya okunamadı
    QString version;
    QString release;
    QString vendor;
    QString architecture;
    qint64 size = 0; // kurulunca kapladığı yer, bayt
};
Info read(QIODevice &file);

} // namespace RpmPackage
