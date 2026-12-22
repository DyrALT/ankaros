#pragma once

// Windows programlarının kısayolları (docs/windows.md). Wine, bir kurulum programının Başlat
// menüsüne eklediği kısayolu .desktop dosyası olarak yazar. Dosya ve süreç işlemleri içermez, birim
// testleri Mac'te de çalışır.
#include "appstore.h"

#include <string>
#include <string_view>
#include <vector>

namespace ankaros {

// .desktop dosyasının Exec değerini argümanlarına ayırır (freedesktop.org Desktop Entry: önce genel
// kaçışlar, sonra tırnaklar ve ters eğik çizgiler). Yer tutucular (%f, %U) atılır. Kabuk
// çalıştırılmaz. Kapanmamış tırnakta boş döner.
std::vector<std::string> desktopArguments(std::string_view exec);

// Kısayolun kimliği, uygulama klasörüne göre .desktop'sız yolu: "wine/Programs/7-Zip/7-Zip File
// Manager". Yol olarak ve komut satırında kullanılır: ".." ve tırnak içeremez.
bool validShortcutId(std::string_view id);

// Kısayolun başlat panelindeki kaydı. Gösterilmeyecekse (gizli, kaldırma programı) name boştur.
InstalledApp makeWindowsApp(const std::string &id, const DesktopEntry &entry);

// Wine'ın açabildiği bir dosya mı: .exe, .msi, .lnk ya da .bat
bool isWindowsFile(std::string_view fileName);

} // namespace ankaros
