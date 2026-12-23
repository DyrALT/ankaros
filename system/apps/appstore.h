#pragma once

// Kurulan paketlerin kaydı ve .desktop dosyalarının okunması (docs/katmanlar.md). Dosya ve süreç
// işlemleri içermez, birim testleri Mac'te de çalışır.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ankaros {

enum class PackageKind
{
    Deb,
    Rpm,
    AppImage,
    Exe,
    Unknown
};

// Paketten gelen metni kayda, uygulama listesine ve terminale yazılabilir yapar: kontrol
// karakterleri boşluk, geçersiz UTF-8 "?" olur (tek bir bozuk ad bütün listeyi okunamaz yapardı),
// uzunu kesilir.
std::string cleanText(std::string_view text, size_t limit = 256);

// Paket türü dosyanın adından anlaşılır
PackageKind packageKind(std::string_view fileName);

// Paket adı kuralı. Debian: küçük harf, rakam, + - . ve en az iki karakter. Fedora'da büyük harf ve
// _ da olabilir, tek karakter de. Ad komut satırına verildiği için - ile başlayamaz.
bool validPackageName(std::string_view name, PackageKind kind);

// Paketlerin kurulduğu katmanlar (karar 0016)
struct LayerInfo
{
    const char *name;
    const char *title;
    PackageKind kind; // katmana kurulan paket türü
};
inline constexpr LayerInfo layers[] = {
    {"debian", "Debian 13", PackageKind::Deb},
    {"fedora", "Fedora 45", PackageKind::Rpm},
    // Debian'ın üstüne Wine (docs/windows.md). Programlar kullanıcının yetkisiyle kurulur, bu
    // servise paket olarak gelmez.
    {"windows", "Windows", PackageKind::Exe},
};
// Katmanın paketlerini apt mi yönetir (yoksa dnf)
constexpr bool usesApt(const LayerInfo &layer)
{
    return layer.kind != PackageKind::Rpm;
}
// Bulunamazsa nullptr
const LayerInfo *layerNamed(std::string_view name);
// Paketin kurulduğu katman. AppImage Debian katmanında açılır.
const LayerInfo *layerFor(PackageKind kind);

// Bir .desktop dosyasının [Desktop Entry] bölümü
struct DesktopEntry
{
    std::string name;
    std::string exec;
    std::string wmClass;
    std::string icon;    // Icon=: simge adı ya da mutlak yol
    std::string version; // X-AppImage-Version
    bool application = false;
    bool terminal = false;
    bool hidden = false; // NoDisplay ya da Hidden
};

// Name[tr] varsa Name'in önüne geçer
DesktopEntry parseDesktopEntry(std::string_view text);

// Exec satırındaki %f, %U gibi yer tutucuları kaldırır, %% yerine % yazar
std::string cleanExec(std::string_view exec);

// Kurulan bir paket. Başlat panelinde görünen bir uygulaması yoksa name boştur.
struct InstalledApp
{
    std::string package;
    std::string layer;
    std::string name;
    std::string command;
    std::vector<std::string> appIds;
    std::string icon; // veri diskindeki simge dosyası, yoksa boş
};

// .desktop dosyasından kayıt oluşturur. Başlat panelinde gösterilmeyecek bir dosyaysa (uygulama
// değil ya da gizli) name boş kalır. Terminal=true olanlar ankaros'un Terminal'inde açılır.
InstalledApp makeInstalledApp(const std::string &package, const std::string &layer,
                              const std::string &desktopId, const DesktopEntry &entry);

// Uygulamalar adıyla ayırt edilir: başka bir katmandan aynı adlı uygulama kuruluysa yenisinin adına
// katmanı eklenir ("Visual Studio Code (Fedora 45)")
void makeNamesUnique(std::vector<InstalledApp> &added, const std::vector<InstalledApp> &installed,
                     const std::string &layerTitle);

// Simge klasöründeki bir dosyanın adı olabilir mi: tek bileşen, "/" ve kontrol karakteri yok,
// "." ya da ".." değil
bool safeIconFile(std::string_view name);

// Paket ve .desktop kimliğinden simge dosyası adı. Farklı çiftlerin aynı ad alması olasılık
// dışı sayılır (12 hanelik özet), ama kesin olarak engellenmez.

std::string iconFileName(std::string_view package, std::string_view id, std::string_view extension);

// FNV-1a 64 bit
uint64_t fnv1a(std::string_view text, uint64_t hash = 14695981039346656037ull);

// Kayıt dosyası: her satırda paket, katman, ad, komut, app_id'ler (boşlukla), simge yolu, alanlar
// sekmeyle ayrılır. Simge alanından önceki biçimde (5 alan) yazılmış kayıtlar da okunur.
std::string formatInstalled(const std::vector<InstalledApp> &apps);
std::vector<InstalledApp> parseInstalled(std::string_view text);

// Mağazadaki seçilmiş bir uygulama (docs/paket-merkezi.md, "Katalog"): birlikte kurulup kaldırılan
// Debian paketleri. İlk paket kayıtlarda uygulamanın adı yerine geçer.
struct StoreEntry
{
    std::string id;
    std::string name;
    std::vector<std::string> packages;
};

// Kataloğun satırları: kimlik, ad, paketler (boşlukla), diğer alanlar arayüz içindir. # ile
// başlayan ve bozuk satırlar atlanır.
std::vector<StoreEntry> parseStore(std::string_view text);

// Kimlik ya da ilk paket adıyla arar, yoksa nullptr
const StoreEntry *findStoreEntry(const std::vector<StoreEntry> &store, std::string_view name);

// "firefox,vlc" -> adlar. Geçersiz bir ad varsa ya da liste boşsa boş döner, tekrarlar atlanır.
std::vector<std::string> parseStoreRequest(std::string_view text);

// AppCatalog'un okuduğu uygulama listesi (docs/uygulama-listesi.md)
std::string formatCatalog(const std::vector<InstalledApp> &apps);

} // namespace ankaros
