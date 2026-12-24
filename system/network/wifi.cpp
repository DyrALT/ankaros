#include "wifi.h"

#include "config.h"
#include "settingsbackup.h"

#include <algorithm>
#include <csignal>
#include <cstdlib>
#include <dirent.h>
#include <fcntl.h>
#include <linux/rfkill.h>
#include <sys/epoll.h>
#include <sys/wait.h>
#include <tuple>
#include <unistd.h>

namespace ankaros {

namespace {

constexpr const char *settingsPath = "/etc/ankaros/wifi.conf";
constexpr const char *supplicantConfigPath = "/run/ankaros/wpa_supplicant.conf";
constexpr double connectTimeout = 30.0;

// Bilgisayarın yazılım anahtarı (dizüstünde Fn tuşu, önceki işletim sistemi) kapalı bırakmış
// olabilir
void setBlocked(bool blocked)
{
    const int fd = open("/dev/rfkill", O_WRONLY | O_CLOEXEC);
    if (fd < 0)
        return;
    rfkill_event event{};
    event.type = RFKILL_TYPE_WLAN;
    event.op = RFKILL_OP_CHANGE_ALL;
    event.soft = blocked;
    if (write(fd, &event, RFKILL_EVENT_SIZE_V1) < 0)
        say("rfkill ayarlanamadı");
    close(fd);
}

// Bilgisayarın donanım anahtarı kapalı mı
bool hardBlocked(const std::string &interface)
{
    const std::string phy = "/sys/class/net/" + interface + "/phy80211";
    bool blocked = false;
    if (DIR *directory = opendir(phy.c_str())) {
        while (const dirent *entry = readdir(directory)) {
            const std::string name = entry->d_name;
            if (name.starts_with("rfkill") && readTrimmed(phy + "/" + name + "/hard") == "1")
                blocked = true;
        }
        closedir(directory);
    }
    return blocked;
}

// Şifre denendi ve kabul edilmedi mi. WPA2'de 4'lü el sıkışma, WPA3'te SAE doğrulaması başarısız
// olur.
bool isWrongPassword(const std::string &event)
{
    return (event.starts_with("CTRL-EVENT-SSID-TEMP-DISABLED") &&
            event.find("reason=WRONG_KEY") != std::string::npos) ||
           (event.starts_with("CTRL-EVENT-AUTH-REJECT") &&
            event.find("auth_type=3") != std::string::npos &&
            (event.find("status_code=1 ") != std::string::npos ||
             event.ends_with("status_code=1") ||
             event.find("status_code=15") != std::string::npos));
}

} // namespace

Wifi::Wifi(int epollFd, Finished finished)
    : m_epollFd(epollFd)
    , m_finished(std::move(finished))
{
    std::string text;
    if (readFile(settingsPath, text))
        m_settings = parseWifiSettings(text);
}

void Wifi::setInterface(const std::string &name)
{
    if (name == m_link.interface())
        return;
    stop();
    // Arayüzü wpa_supplicant açar, kart kapalıysa (rfkill) açılması da başarısız olurdu
    if (!name.empty() && m_settings.enabled)
        setBlocked(false);
    m_link.setInterface(name);
    if (name.empty()) {
        say("Wi-Fi kartı çıkarıldı");
        return;
    }
    say("Wi-Fi kartı: " + name);
    if (m_settings.enabled)
        start();
    else
        run({"ip", "link", "set", name, "down"});
}

void Wifi::start()
{
    m_startAt = -1;
    // country: 5 GHz kanalları ülkeye göre açılır. pmf=1: ağ destekliyorsa yönetim çerçeveleri de
    // korunur. sae_pwe=2: WPA3'ün eski ve yeni şifre yöntemlerinin ikisi de (6 GHz yenisini ister).
    replaceFile(supplicantConfigPath,
                "ctrl_interface=DIR=/run/wpa_supplicant\nupdate_config=0\ncountry=TR\npmf=1\n"
                "sae_pwe=2\n",
                0600);
    m_supplicant = spawn({"wpa_supplicant", "-q", "-D", "nl80211", "-i", m_link.interface(), "-c",
                          supplicantConfigPath});
    m_openAt = now() + 0.1;
}

void Wifi::stop()
{
    finish("Bağlanma iptal edildi");
    m_link.down();
    m_wpa.close();
    m_startAt = m_openAt = -1;
    m_ids.clear();
    m_visible.clear();
    m_state.clear();
    m_ssid.clear();
    if (m_supplicant > 0) {
        kill(m_supplicant, SIGTERM);
        int status = 0;
        waitpid(m_supplicant, &status, 0);
        m_supplicant = 0;
    }
}

void Wifi::ready()
{
    m_openAt = -1;
    epoll_event event{};
    event.events = EPOLLIN;
    event.data.fd = m_wpa.eventFd();
    epoll_ctl(m_epollFd, EPOLL_CTL_ADD, m_wpa.eventFd(), &event);
    for (const SavedNetwork &network : m_settings.networks)
        add(network);
    enableSaved();
    m_wpa.request("SCAN");
    refresh();
}

void Wifi::childExited(pid_t pid)
{
    m_link.childExited(pid);
    if (pid != m_supplicant)
        return;
    m_supplicant = 0;
    say("wpa_supplicant bitti, 2 sn sonra yeniden başlatılacak");
    stop();
    m_startAt = now() + 2.0;
}

std::string Wifi::setEnabled(bool enabled)
{
    if (m_link.interface().empty())
        return "Wi-Fi kartı yok";
    if (enabled == m_settings.enabled)
        return {};
    m_settings.enabled = enabled;
    setBlocked(!enabled);
    if (enabled) {
        run({"ip", "link", "set", m_link.interface(), "up"});
        start();
    } else {
        stop();
        run({"ip", "link", "set", m_link.interface(), "down"});
    }
    return save() ? "" : "Ayar kaydedilemedi";
}

std::string Wifi::scan()
{
    if (!m_wpa.isOpen())
        return "Wi-Fi kapalı";
    // TYPE=ONLY: tarama sonucu başka bir kayıtlı ağa geçmeye yol açmasın. Zaten tarıyorsa FAIL-BUSY
    // döner, sonuç yine gelir.
    m_wpa.request(m_ssid.empty() ? "SCAN" : "SCAN TYPE=ONLY");
    return {};
}

std::string Wifi::add(const SavedNetwork &network)
{
    const std::string id = m_wpa.request("ADD_NETWORK");
    if (id.empty() || id.find_first_not_of("0123456789") != std::string::npos)
        return {};
    std::vector<std::string> settings = {"ssid " + toHex(network.ssid), "scan_ssid 1"};
    if (network.security == "psk") {
        settings.push_back("key_mgmt WPA-PSK WPA-PSK-SHA256 SAE");
        settings.push_back("psk \"" + network.password + "\"");
    } else if (network.security == "sae") {
        settings.push_back("key_mgmt SAE");
        settings.push_back("ieee80211w 2");
        settings.push_back("sae_password \"" + network.password + "\"");
    } else if (network.security == "owe") {
        settings.push_back("key_mgmt OWE");
        settings.push_back("ieee80211w 2");
    } else {
        settings.push_back("key_mgmt NONE");
    }
    for (const std::string &setting : settings) {
        if (!m_wpa.ok("SET_NETWORK " + id + " " + setting)) {
            say("wpa_supplicant ağı kabul etmedi: " + setting.substr(0, setting.find(' ')));
            m_wpa.request("REMOVE_NETWORK " + id);
            return {};
        }
    }
    m_ids[network.ssid] = id;
    return id;
}

void Wifi::removeFromSupplicant(const std::string &ssid)
{
    const auto it = m_ids.find(ssid);
    if (it == m_ids.end())
        return;
    m_wpa.request("REMOVE_NETWORK " + it->second);
    m_ids.erase(it);
}

void Wifi::enableSaved()
{
    for (const SavedNetwork &network : m_settings.networks) {
        const auto it = m_ids.find(network.ssid);
        if (it != m_ids.end() && network.autoconnect)
            m_wpa.request("ENABLE_NETWORK " + it->second);
    }
}

std::string Wifi::connect(const std::string &ssid, const std::string &password)
{
    if (!m_wpa.isOpen())
        return "Wi-Fi kapalı";
    if (ssid.empty() || ssid.size() > 32)
        return "Ağ adı 1-32 bayt olmalı";
    finish("Başka bir ağa bağlanılıyor");
    if (ssid == m_ssid && password.empty()) {
        // Zaten içinde: sonucu istemci beklemeye başladıktan sonra bildir
        m_connecting = true;
        m_candidate = {};
        m_candidate.ssid = ssid;
        if (const SavedNetwork *saved = m_settings.find(ssid))
            m_candidate = *saved;
        m_connectDeadline = now() + connectTimeout;
        return {};
    }

    SavedNetwork candidate;
    if (const SavedNetwork *saved = m_settings.find(ssid))
        candidate = *saved;
    candidate.ssid = ssid;
    const auto visible = std::find_if(m_visible.begin(), m_visible.end(),
                                      [&](const auto &network) { return network.ssid == ssid; });
    if (visible != m_visible.end())
        candidate.security = visible->security;
    else if (!password.empty()) // gizli ağ: güvenliği görünmez, şifre varsa WPA'dır
        candidate.security = "psk";
    if (!password.empty())
        candidate.password = password;
    if (candidate.security == "open" || candidate.security == "owe")
        candidate.password.clear();
    const std::string problem = passwordProblem(candidate.security, candidate.password);
    if (!problem.empty())
        return problem;

    removeFromSupplicant(ssid);
    const std::string id = add(candidate);
    if (id.empty()) {
        if (const SavedNetwork *saved = m_settings.find(ssid))
            add(*saved);
        return "Ağ ayarlanamadı";
    }
    m_connecting = true;
    m_candidate = candidate;
    m_connectDeadline = now() + connectTimeout;
    // Öteki ağları devre dışı bırakır. Bağlantı kopunca ya da olmayınca enableSaved geri açar.
    m_wpa.request("SELECT_NETWORK " + id);
    return {};
}

void Wifi::finish(const std::string &error)
{
    if (!m_connecting)
        return;
    m_connecting = false;
    m_connectDeadline = -1;
    std::string result = error;
    if (error.empty()) {
        m_settings.put(m_candidate);
        if (!save())
            result = "Ağa bağlanıldı ama ayar kaydedilemedi";
    } else {
        say("bağlanılamadı: " + error);
        removeFromSupplicant(m_candidate.ssid);
        if (const SavedNetwork *saved = m_settings.find(m_candidate.ssid))
            add(*saved);
        enableSaved(); // önceki ağa geri dön
    }
    m_candidate = {};
    m_finished(result);
}

std::string Wifi::forget(const std::string &ssid)
{
    if (!m_settings.find(ssid))
        return "Kayıtlı böyle bir ağ yok";
    if (m_connecting && m_candidate.ssid == ssid)
        finish("Bağlanma iptal edildi");
    m_settings.remove(ssid);
    removeFromSupplicant(ssid);
    enableSaved();
    refresh();
    return save() ? "" : "Ayar kaydedilemedi";
}

std::string Wifi::setAutoconnect(const std::string &ssid, bool autoconnect)
{
    SavedNetwork *network = m_settings.find(ssid);
    if (!network)
        return "Kayıtlı böyle bir ağ yok";
    network->autoconnect = autoconnect;
    // İçinde olunan ağdan çıkılmaz, ayar bir sonraki bağlantı içindir
    const auto it = m_ids.find(ssid);
    if (it != m_ids.end() && m_ssid.empty() && !m_connecting)
        m_wpa.request((autoconnect ? "ENABLE_NETWORK " : "DISABLE_NETWORK ") + it->second);
    return save() ? "" : "Ayar kaydedilemedi";
}

std::string Wifi::configure(const std::string &ssid, const NetworkConfig &config)
{
    SavedNetwork *network = m_settings.find(ssid);
    if (!network)
        return "Kayıtlı böyle bir ağ yok";
    std::string error = validateNetworkConfig(config);
    if (error.empty() && ssid == m_ssid && m_link.active())
        error = m_link.up(config);
    if (!error.empty())
        return error;
    network->ip = config;
    return save() ? "" : "Ayar kaydedilemedi";
}

bool Wifi::save()
{
    if (!replaceFile(settingsPath, formatWifiSettings(m_settings), 0600))
        return false;
    backupSettings();
    return true;
}

bool Wifi::handle(int fd)
{
    if (fd < 0 || fd != m_wpa.eventFd())
        return false;
    for (const std::string &text : m_wpa.events())
        event(text);
    refresh();
    return true;
}

void Wifi::event(const std::string &event)
{
    if (event.starts_with("CTRL-EVENT-DISCONNECTED") && !m_connecting) {
        // SELECT_NETWORK öteki ağları kapatmıştı. Kendiliğinden bağlanması istenmeyen ağa geri
        // dönülmez.
        const SavedNetwork *network = m_settings.find(m_ssid);
        if (network && !network->autoconnect && m_ids.contains(m_ssid))
            m_wpa.request("DISABLE_NETWORK " + m_ids[m_ssid]);
        enableSaved();
    } else if (m_connecting && isWrongPassword(event)) {
        finish("Şifre yanlış");
    }
}

void Wifi::readNetworks()
{
    // Cevap en çok 4 KB'dir: kalan erişim noktaları son id'den sonra istenir.
    // MASK: id, seviye, bayraklar, SSID.
    std::vector<VisibleNetwork> networks;
    for (int next = 0, round = 0; round < 32; ++round) {
        const std::string reply =
            m_wpa.request("BSS RANGE=" + std::to_string(next) + "- MASK=0x1881");
        const int last = parseBss(reply, networks);
        if (last < next)
            break;
        next = last + 1;
    }
    m_visible = mergeNetworks(networks);
}

void Wifi::refresh()
{
    if (!m_wpa.isOpen())
        return;
    auto status = parseKeyValues(m_wpa.request("STATUS"));
    if (status.empty())
        return;
    m_state = status["wpa_state"];
    readNetworks();
    if (m_state == "COMPLETED") {
        const std::string ssid = decodeSsid(status["ssid"]);
        m_frequency = std::atoi(status["freq"].c_str());
        m_keyManagement = status["key_mgmt"];
        m_level = -100;
        for (const VisibleNetwork &network : m_visible) {
            if (network.ssid == ssid)
                m_level = network.level;
        }
        const auto signal = parseKeyValues(m_wpa.request("SIGNAL_POLL"));
        if (const auto it = signal.find("RSSI"); it != signal.end())
            m_level = std::atoi(it->second.c_str());
        const bool wanted = m_connecting && m_candidate.ssid == ssid;
        if (ssid != m_ssid || !m_link.active()) {
            m_link.down();
            m_ssid = ssid;
            const SavedNetwork *network = wanted ? &m_candidate : m_settings.find(ssid);
            const std::string error = m_link.up(network ? network->ip : NetworkConfig{});
            if (!error.empty())
                say(displaySsid(ssid) + ": " + error);
        }
        if (wanted)
            finish({});
    } else if (m_state == "DISCONNECTED" || m_state == "INACTIVE" || m_state == "SCANNING" ||
               m_state == "INTERFACE_DISABLED") {
        // Ara durumlar (ör. grup anahtarının yenilenmesi) bağlantının koptuğu anlamına gelmez
        m_link.down();
        m_ssid.clear();
    }
}

void Wifi::update()
{
    const double t = now();
    m_link.update();
    if (m_startAt >= 0 && t >= m_startAt)
        start();
    if (m_openAt >= 0 && t >= m_openAt) {
        if (m_wpa.open(m_link.interface()))
            ready();
        else
            m_openAt = t + 0.2;
    }
    if (m_connecting && t >= m_connectDeadline)
        finish("Ağa bağlanılamadı");
}

double Wifi::deadline() const
{
    double earliest = -1;
    for (double time : {m_link.deadline(), m_startAt, m_openAt, m_connectDeadline}) {
        if (time >= 0 && (earliest < 0 || time < earliest))
            earliest = time;
    }
    return earliest;
}

void Wifi::appendStatus(std::vector<std::string> &lines) const
{
    const std::string &interface = m_link.interface();
    lines.push_back("wifi.interface\t" + interface);
    if (interface.empty())
        return;
    const std::string ssid = m_connecting ? m_candidate.ssid : m_ssid;
    const std::string address = m_link.address();
    const std::string state = !m_settings.enabled                         ? "off"
                              : m_connecting                              ? "connecting"
                              : m_ssid.empty()                            ? "disconnected"
                              : address.empty() || m_state != "COMPLETED" ? "connecting"
                                                                          : "connected";
    lines.push_back(std::string("wifi.enabled\t") + (m_settings.enabled ? "1" : "0"));
    lines.push_back(std::string("wifi.blocked\t") + (hardBlocked(interface) ? "1" : "0"));
    lines.push_back("wifi.state\t" + state);
    lines.push_back("wifi.ssid\t" + toHex(ssid));
    lines.push_back("wifi.name\t" + displaySsid(ssid));
    lines.push_back("wifi.mac\t" + m_link.mac());
    if (!m_ssid.empty()) {
        lines.push_back("wifi.signal\t" + std::to_string(signalBars(m_level)));
        lines.push_back("wifi.band\t" + bandName(m_frequency));
        lines.push_back("wifi.security\t" + securityName(m_keyManagement));
        lines.push_back("wifi.address\t" + address);
        lines.push_back("wifi.gateway\t" + m_link.gateway());
        lines.push_back("wifi.dns\t" + m_link.dns());
    }

    // Sıra: içinde olunan ağ, kayıtlılar, güçlüden zayıfa, ada göre. Kapsama dışındaki kayıtlı
    // ağlar sonda, 0 çubukla.
    struct Row
    {
        std::string ssid;
        std::string security;
        int bars;
    };
    std::vector<Row> rows;
    for (const VisibleNetwork &network : m_visible)
        rows.push_back({network.ssid, network.security, signalBars(network.level)});
    for (const SavedNetwork &network : m_settings.networks) {
        if (std::none_of(rows.begin(), rows.end(),
                         [&](const Row &row) { return row.ssid == network.ssid; }))
            rows.push_back(
                {network.ssid, network.security, network.ssid == m_ssid ? signalBars(m_level) : 0});
    }
    std::sort(rows.begin(), rows.end(), [&](const Row &a, const Row &b) {
        const auto key = [&](const Row &row) {
            return std::make_tuple(row.ssid != m_ssid, row.bars == 0,
                                   m_settings.find(row.ssid) == nullptr, -row.bars, row.ssid);
        };
        return key(a) < key(b);
    });
    for (const Row &row : rows) {
        const SavedNetwork *saved = m_settings.find(row.ssid);
        std::string line = "wifi.network\t" + toHex(row.ssid) + "\t" + displaySsid(row.ssid) +
                           "\t" + std::to_string(row.bars) + "\t" + row.security + "\t" +
                           (saved ? "1" : "0") + "\t" + (saved && saved->autoconnect ? "1" : "0");
        if (saved)
            line += "\t" + saved->ip.mode + "\t" + saved->ip.address + "\t" + saved->ip.gateway +
                    "\t" + joinWords(saved->ip.dns);
        lines.push_back(line);
    }
}

void Wifi::shutdown()
{
    stop();
}

} // namespace ankaros
