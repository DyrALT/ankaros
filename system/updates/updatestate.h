#pragma once

#include <map>
#include <string>
#include <vector>

namespace ankaros {

// Güncelleme servisinin aygıta ve ağa dokunmayan kısmı (docs/guncelleme.md)

// İmzalı bildirimden (X.guncelleme) kullanıcıya gösterilenler
struct UpdateManifest
{
    std::string version;
    std::string file; // sıkıştırılmış imajın adı
    long long size = 0;
    std::vector<std::string> notes;

    bool valid() const { return !version.empty(); }
};
// Eksik ya da bozuksa geçersiz döner. Dosya adında yol olamaz.
UpdateManifest parseManifest(const std::string &text);

// "ankaros-guncelle durum" çıktısı: "ad=değer" satırları
std::map<std::string, std::string> parseStatus(const std::string &text);

// a, b'den yeni mi (X.Y.Z)
bool isNewer(const std::string &a, const std::string &b);

} // namespace ankaros
