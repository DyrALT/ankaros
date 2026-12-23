#pragma once

#include "netconfig.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ankaros {

// Wi-Fi'nin Linux'a bağlı olmayan kısmı: kayıtlı ağlar, wpa_supplicant cevaplarının çözülmesi.
// SSID her yerde ham bayt dizisidir (UTF-8 olmak zorunda değil), protokolde ve dosyada onaltılık
// yazılır.

// Güvenlik türleri: open, owe (şifresiz ama şifrelenmiş), psk (WPA/WPA2, WPA3 geçiş kipi dahil),
// sae (yalnızca WPA3), enterprise ve wep (ikisi desteklenmez)
struct SavedNetwork
{
    std::string ssid;
    std::string security = "open";
    std::string password;
    bool autoconnect = true;
    NetworkConfig ip;
};

// /etc/ankaros/wifi.conf (yalnızca root okur). Biçim: docs/ag.md
struct WifiSettings
{
    bool enabled = true;
    std::vector<SavedNetwork> networks;

    const SavedNetwork *find(std::string_view ssid) const;
    SavedNetwork *find(std::string_view ssid);
    // Aynı adlı ağ varsa yerine koyar
    void put(const SavedNetwork &network);
    void remove(std::string_view ssid);
};

WifiSettings parseWifiSettings(const std::string &text);
std::string formatWifiSettings(const WifiSettings &settings);

struct VisibleNetwork
{
    std::string ssid;
    std::string security;
    int level = -100; // dBm
};

std::string toHex(std::string_view bytes);
bool fromHex(std::string_view hex, std::string &bytes);
// wpa_supplicant'ın yazdığı SSID ("Ev \xc4\xb0", "\"a\"") -> ham baytlar
std::string decodeSsid(std::string_view text);
// Ekranda gösterilecek ad: denetim karakterleri boşluk olur (sekme ve satır sonu protokolü bozardı)
std::string displaySsid(std::string_view ssid);

// "ad=değer" satırları (STATUS, SIGNAL_POLL)
std::map<std::string, std::string> parseKeyValues(std::string_view text);
// "BSS RANGE=" cevabındaki erişim noktalarını networks'e ekler. Son id'yi döner, kayıt yoksa -1.
int parseBss(std::string_view text, std::vector<VisibleNetwork> &networks);
// Aynı ağın erişim noktalarını birleştirir (en güçlüsü kalır), gizli ağları atar
std::vector<VisibleNetwork> mergeNetworks(const std::vector<VisibleNetwork> &networks);

std::string securityFromFlags(std::string_view flags);
// 1-3 çubuk
int signalBars(int level);
// 5180 -> "5 GHz"
std::string bandName(int frequency);
// STATUS'taki key_mgmt -> "WPA3"
std::string securityName(std::string_view keyManagement);
// Şifre bu güvenlik türü için geçersizse ekranda gösterilecek mesaj, geçerliyse boş
std::string passwordProblem(std::string_view security, std::string_view password);

} // namespace ankaros
