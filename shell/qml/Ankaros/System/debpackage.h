#pragma once

#include <QByteArray>
#include <QHash>
#include <QIODevice>
#include <QString>

// .deb dosyasının başlığındaki bilgiler (Paket Merkezi'nin onay penceresi). Dosya güvenilmez kabul
// edilir: yalnızca küçük olan "control" üyesi okunur, boyutlar sınırlıdır. Kurulumu ankaros-apps
// yapar.
namespace DebPackage {

// ar arşivindeki control.tar[.gz|.xz|.zst] üyesinin adı ve içeriği. Bulunamazsa ad boştur.
struct Member
{
    QByteArray name;
    QByteArray data;
};
Member controlMember(QIODevice &file);

// Açılmış control.tar içindeki "control" dosyasının metni, yoksa boş
QByteArray controlText(const QByteArray &tar);

// "Alan: değer" satırları. Devam satırları (boşlukla başlayan) atlanır.
QHash<QString, QString> parseControl(const QByteArray &text);

} // namespace DebPackage
