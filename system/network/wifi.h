#pragma once

#include "link.h"
#include "wifisettings.h"
#include "wpacontrol.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ankaros {

// Wi-Fi: wpa_supplicant'ı çalıştırır, kayıtlı ağları ona verir, tarama ve bağlanmayı yönetir. Ağa
// girilince o ağın IP ayarı Link ile uygulanır. Kart yoksa (interface boş) hiçbir şey yapmaz.
class Wifi
{
public:
    // Bağlanma isteği sonuçlanınca çağrılır (hata mesajı, başarılıysa boş)
    using Finished = std::function<void(const std::string &error)>;

    Wifi(int epollFd, Finished finished);

    void setInterface(const std::string &name);

    // Komutlar hata mesajı döner, başarılıysa boş
    std::string setEnabled(bool enabled);
    std::string scan();
    // Boş dönerse bağlanma başladı, sonucu Finished bildirir
    std::string connect(const std::string &ssid, const std::string &password);
    std::string forget(const std::string &ssid);
    std::string setAutoconnect(const std::string &ssid, bool autoconnect);
    std::string configure(const std::string &ssid, const NetworkConfig &config);

    bool handle(int fd);
    void childExited(pid_t pid);
    void update();
    // Durumu wpa_supplicant'tan okur, IP katmanını buna göre açar ya da kapatır
    void refresh();
    double deadline() const;
    void appendStatus(std::vector<std::string> &lines) const;
    void shutdown();

private:
    void start();
    void stop();
    void ready();
    void event(const std::string &event);
    // Ağı wpa_supplicant'a ekler, id'sini döner (hata olursa boş)
    std::string add(const SavedNetwork &network);
    void removeFromSupplicant(const std::string &ssid);
    void enableSaved();
    void finish(const std::string &error);
    bool save();
    void readNetworks();

    int m_epollFd;
    Finished m_finished;
    WifiSettings m_settings;
    Link m_link{600};
    WpaControl m_wpa;
    pid_t m_supplicant = 0;
    double m_startAt = -1; // wpa_supplicant'ı (yeniden) başlatma zamanı
    double m_openAt = -1;  // denetim soketini deneme zamanı

    std::map<std::string, std::string> m_ids; // ssid -> wpa_supplicant'taki id
    std::vector<VisibleNetwork> m_visible;
    std::string m_state; // wpa_state
    std::string m_ssid;  // içinde olunan ağ
    int m_level = -100;
    int m_frequency = 0;
    std::string m_keyManagement;

    bool m_connecting = false;
    SavedNetwork m_candidate;
    double m_connectDeadline = -1;
};

} // namespace ankaros
