#pragma once

// AppImage dosyalarının adı ve ELF başlığı (docs/katmanlar.md). Dosya güvenilmez ve hiç
// çalıştırılmaz: içindeki squashfs'in yeri başlıktan hesaplanır, onu katmandaki unsquashfs açar.
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace ankaros {

// Dosyanın verilen yerinden en çok size bayt okur, daha kısaysa kısa döner
using ReadAt = std::function<std::string(uint64_t offset, size_t size)>;

struct AppImageInfo
{
    std::string error;   // boş değilse kurulamaz
    uint64_t offset = 0; // squashfs'in başladığı yer
};

// machine: beklenen işlemci, ELF e_machine değeri
AppImageInfo readAppImage(const ReadAt &readAt, uint64_t fileSize, uint16_t machine);

// "/ev/Obsidian-1.9.2-arm64.AppImage" -> "Obsidian"
std::string appImageTitle(std::string_view path);

// Listede kullanılan paket adı: "obsidian.appimage". Ek, aynı adlı .deb paketinden ayırır. Dosya
// adından geçerli bir ad çıkmazsa boş döner.
std::string appImagePackage(std::string_view path);
bool isAppImagePackage(std::string_view package);

// .desktop'ın Exec satırından başlatma komutu: program yerine directory/AppRun, APPDIR ile. Exec
// "env AD=değer program" biçimindeyse değişkenler korunur. --no-sandbox atılır, uygulamalar kendi
// sandbox'larını katmanda kurabiliyor.
std::string appImageCommand(std::string_view exec, const std::string &directory);

} // namespace ankaros
