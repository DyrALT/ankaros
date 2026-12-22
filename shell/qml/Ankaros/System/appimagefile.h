#pragma once

#include <QIODevice>
#include <QString>

// AppImage dosyasının bilgileri (Paket Merkezi'nin onay penceresi). Dosya güvenilmez kabul edilir:
// yalnızca sabit boyutlu ELF başlığı okunur, dosya burada çalıştırılmaz. Kurulumu ankaros-apps
// yapar.
namespace AppImageFile {

struct Info
{
    int type = 0;         // AppImage biçimi, 1 ya da 2. 0 ise geçerli bir AppImage değil
    QString architecture; // aarch64 ya da x86_64, tanınmıyorsa boş
};
Info read(QIODevice &file);

// "Obsidian-1.9.2-arm64.AppImage" -> "Obsidian" ve "1.9.2". Sürüm anlaşılmıyorsa boştur.
struct Title
{
    QString name;
    QString version;
};
Title parseFileName(const QString &fileName);

} // namespace AppImageFile
