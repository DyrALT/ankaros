#pragma once

#include "netconfig.h"

#include <string>
#include <sys/types.h>
#include <vector>

namespace ankaros {

// Ağ servisinin ortak yardımcıları
double now();
void say(const std::string &message);
pid_t spawn(const std::vector<std::string> &arguments);
// Kısa komutu (ip) çalıştırıp bitmesini bekler
bool run(const std::vector<std::string> &arguments);
std::string readTrimmed(const std::string &path);
// Dosyayı geçici ad üzerinden değiştirir: elektrik kesilse de eski ya da yeni hâli tam kalır
bool replaceFile(const std::string &path, const std::string &text, mode_t mode);

// Bir ağ arayüzünün IP katmanı: bağlantı kurulunca (kablo takılınca, Wi-Fi ağına girilince) up()
// ile DHCP ya da statik adres ayarlanır, kopunca down() hepsini geri alır. Kopuk arayüzde rota
// kalmadığı için trafik öteki arayüze geçer.
class Link
{
public:
    // metric: varsayılan rotanın önceliği, küçük olan kazanır (0 ise belirtilmez)
    explicit Link(int metric)
        : m_metric(metric)
    {}

    void setInterface(const std::string &name);
    const std::string &interface() const { return m_interface; }
    bool active() const { return m_active; }
    const NetworkConfig &config() const { return m_config; }

    // Hata mesajı döner, başarılıysa boş
    std::string up(const NetworkConfig &config);
    void down();
    // Yalnızca ayarı saklar, arayüz etkinse uygular
    std::string configure(const NetworkConfig &config);

    void childExited(pid_t pid);
    void update();
    // Yeniden başlatma zamanı, yoksa -1
    double deadline() const { return m_dhcpRestartAt; }

    std::string address() const;
    std::string gateway() const;
    std::string dns() const;
    std::string mac() const;

private:
    void startDhcp();
    void stopDhcp();
    void clear();

    std::string m_interface;
    int m_metric;
    bool m_active = false;
    NetworkConfig m_config;
    pid_t m_dhcp = 0;
    double m_dhcpRestartAt = -1;
};

} // namespace ankaros
