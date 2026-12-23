#pragma once

#include <functional>
#include <string>
#include <vector>

namespace ankaros {

// Çıkarılabilir disklerin (USB bellek, SD kart) bölümleri: ad, biçim ve bağlama ayarları
// (docs/dosyalar.md, "USB bellekler"). Aygıtlara dokunmayan kısım burada, bağlama işi main.cpp'de.
inline constexpr const char *mediaDirectory = "/run/media";

// udev'in blkid ile bulduğu bilgiler (/run/udev/data/b8:1)
struct FilesystemInfo
{
    std::string type;  // vfat, exfat, ntfs, ext4
    std::string label; // yoksa boş
    bool efi = false;  // EFI sistem bölümü: kullanıcıya gösterilmez
};
FilesystemInfo parseUdevData(const std::string &text);

// udev etiketteki bazı karakterleri "\x20" biçiminde yazar
std::string decodeUdevString(const std::string &text);

// Klasör adı olabilecek etiket: '/', denetim karakterleri ve baştaki nokta çıkarılır, geçersiz
// UTF-8
// '_' olur. Bir şey kalmazsa "USB Bellek".
std::string folderName(const std::string &label);
// Kullanılmayan ad: "KINGSTON" doluysa "KINGSTON 2"
std::string uniqueName(const std::string &name,
                       const std::function<bool(const std::string &)> &taken);

// Çekirdeğin dosya sistemi sürücüsü ve seçenekleri. Sahibi olmayan biçimlerde (FAT, NTFS) dosyalar
// yalnızca uid'nindir.
struct MountSettings
{
    std::string driver; // desteklenmiyorsa boş
    std::string options;
};
MountSettings mountSettings(const std::string &type, unsigned uid, unsigned gid);

// /proc/self/mountinfo: aygıt numarası ("8:1") ve bağlandığı yer
struct MountEntry
{
    std::string device;
    std::string target;
};
std::vector<MountEntry> parseMountInfo(const std::string &text);

} // namespace ankaros
