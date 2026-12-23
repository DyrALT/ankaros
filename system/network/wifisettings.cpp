#include "wifisettings.h"

#include "config.h"

#include <algorithm>
#include <cstdlib>

namespace ankaros {

namespace {

// Her satır için çağırır (satır sonu hariç)
template <typename Function> void eachLine(std::string_view text, Function function)
{
    for (size_t start = 0; start < text.size();) {
        const size_t end = std::min(text.find('\n', start), text.size());
        function(text.substr(start, end - start));
        start = end + 1;
    }
}

int hexDigit(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

bool contains(std::string_view text, std::string_view part)
{
    return text.find(part) != std::string_view::npos;
}

} // namespace

const SavedNetwork *WifiSettings::find(std::string_view ssid) const
{
    for (const SavedNetwork &network : networks) {
        if (network.ssid == ssid)
            return &network;
    }
    return nullptr;
}

SavedNetwork *WifiSettings::find(std::string_view ssid)
{
    return const_cast<SavedNetwork *>(static_cast<const WifiSettings *>(this)->find(ssid));
}

void WifiSettings::put(const SavedNetwork &network)
{
    if (SavedNetwork *existing = find(network.ssid))
        *existing = network;
    else
        networks.push_back(network);
}

void WifiSettings::remove(std::string_view ssid)
{
    std::erase_if(networks, [&](const SavedNetwork &network) { return network.ssid == ssid; });
}

WifiSettings parseWifiSettings(const std::string &text)
{
    WifiSettings settings;
    SavedNetwork *current = nullptr;
    for (const ConfigEntry &entry : parseConfig(text).entries) {
        if (entry.key == "enabled") {
            settings.enabled = entry.value != "no";
        } else if (entry.key == "network") {
            // Kayıt "network" satırıyla başlar. Adı bozuksa ayrıntıları da atlanır.
            std::string ssid;
            current = nullptr;
            if (!fromHex(entry.value, ssid) || ssid.empty() || ssid.size() > 32 ||
                settings.find(ssid))
                continue;
            settings.networks.push_back({});
            current = &settings.networks.back();
            current->ssid = ssid;
        } else if (current) {
            if (entry.key == "security")
                current->security = entry.value;
            else if (entry.key == "password")
                fromHex(entry.value, current->password);
            else if (entry.key == "autoconnect")
                current->autoconnect = entry.value != "no";
            else if (entry.key == "mode")
                current->ip.mode = entry.value;
            else if (entry.key == "address")
                current->ip.address = entry.value;
            else if (entry.key == "gateway")
                current->ip.gateway = entry.value;
            else if (entry.key == "dns")
                current->ip.dns = splitWords(entry.value);
        }
    }
    for (SavedNetwork &network : settings.networks) {
        if (!validateNetworkConfig(network.ip).empty())
            network.ip = {};
    }
    return settings;
}

std::string formatWifiSettings(const WifiSettings &settings)
{
    std::string text = "# ankaros Wi-Fi ayarları (docs/ag.md). Ayarlar › Ağ'dan değiştirilir.\n"
                       "# Ağ adları ve şifreler onaltılık yazılır (şifrelenmiş değildir).\n";
    text += std::string("enabled = ") + (settings.enabled ? "yes" : "no") + "\n";
    for (const SavedNetwork &network : settings.networks) {
        text += "\n# " + displaySsid(network.ssid) + "\n";
        text += "network = " + toHex(network.ssid) + "\n";
        text += "security = " + network.security + "\n";
        if (!network.password.empty())
            text += "password = " + toHex(network.password) + "\n";
        text += std::string("autoconnect = ") + (network.autoconnect ? "yes" : "no") + "\n";
        if (network.ip.mode == "static") {
            text += "mode = static\naddress = " + network.ip.address + "\n";
            if (!network.ip.gateway.empty())
                text += "gateway = " + network.ip.gateway + "\n";
            if (!network.ip.dns.empty())
                text += "dns = " + joinWords(network.ip.dns) + "\n";
        }
    }
    return text;
}

std::string toHex(std::string_view bytes)
{
    static const char digits[] = "0123456789abcdef";
    std::string hex;
    for (unsigned char c : bytes) {
        hex += digits[c >> 4];
        hex += digits[c & 15];
    }
    return hex;
}

bool fromHex(std::string_view hex, std::string &bytes)
{
    bytes.clear();
    if (hex.size() % 2 != 0)
        return false;
    for (size_t i = 0; i < hex.size(); i += 2) {
        const int high = hexDigit(hex[i]);
        const int low = hexDigit(hex[i + 1]);
        if (high < 0 || low < 0) {
            bytes.clear();
            return false;
        }
        bytes += static_cast<char>(high * 16 + low);
    }
    return true;
}

std::string decodeSsid(std::string_view text)
{
    std::string ssid;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '\\' || i + 1 >= text.size()) {
            ssid += text[i];
            continue;
        }
        const char code = text[++i];
        if (code == 'n') {
            ssid += '\n';
        } else if (code == 'r') {
            ssid += '\r';
        } else if (code == 't') {
            ssid += '\t';
        } else if (code == 'e') {
            ssid += '\033';
        } else if (code == 'x' && i + 2 < text.size() && hexDigit(text[i + 1]) >= 0 &&
                   hexDigit(text[i + 2]) >= 0) {
            ssid += static_cast<char>(hexDigit(text[i + 1]) * 16 + hexDigit(text[i + 2]));
            i += 2;
        } else {
            ssid += code; // \" ve \\ .
        }
    }
    return ssid;
}

std::string displaySsid(std::string_view ssid)
{
    std::string name(ssid);
    for (char &c : name) {
        if (static_cast<unsigned char>(c) < 32 || c == 127)
            c = ' ';
    }
    return name;
}

std::map<std::string, std::string> parseKeyValues(std::string_view text)
{
    std::map<std::string, std::string> values;
    eachLine(text, [&](std::string_view line) {
        const size_t equals = line.find('=');
        if (equals != std::string_view::npos)
            values[std::string(line.substr(0, equals))] = std::string(line.substr(equals + 1));
    });
    return values;
}

int parseBss(std::string_view text, std::vector<VisibleNetwork> &networks)
{
    int last = -1;
    eachLine(text, [&](std::string_view line) {
        const size_t equals = line.find('=');
        if (equals == std::string_view::npos)
            return;
        const std::string_view key = line.substr(0, equals);
        const std::string value(line.substr(equals + 1));
        if (key == "id") {
            last = std::max(last, std::atoi(value.c_str()));
            networks.push_back({});
            networks.back().security = "open";
        } else if (networks.empty() || last < 0) {
            return;
        } else if (key == "level") {
            networks.back().level = std::atoi(value.c_str());
        } else if (key == "flags") {
            networks.back().security = securityFromFlags(value);
        } else if (key == "ssid") {
            networks.back().ssid = decodeSsid(value);
        }
    });
    return last;
}

std::vector<VisibleNetwork> mergeNetworks(const std::vector<VisibleNetwork> &networks)
{
    std::vector<VisibleNetwork> merged;
    for (const VisibleNetwork &network : networks) {
        // Gizli ağın adı boştur ya da NUL'larla doldurulur
        if (network.ssid.find_first_not_of('\0') == std::string::npos)
            continue;
        const auto same = std::find_if(merged.begin(), merged.end(), [&](const auto &other) {
            return other.ssid == network.ssid;
        });
        if (same == merged.end())
            merged.push_back(network);
        else if (network.level > same->level)
            *same = network;
    }
    return merged;
}

std::string securityFromFlags(std::string_view flags)
{
    // "[WPA2-PSK+SAE-CCMP][ESS]". PSK de sunan ağ psk sayılır, bağlanırken WPA3 yine denenir.
    if (contains(flags, "PSK"))
        return "psk";
    if (contains(flags, "SAE"))
        return "sae";
    if (contains(flags, "EAP"))
        return "enterprise";
    if (contains(flags, "WEP"))
        return "wep";
    if (contains(flags, "OWE") && !contains(flags, "OWE-TRANS-OPEN"))
        return "owe";
    return "open";
}

int signalBars(int level)
{
    return level >= -60 ? 3 : level >= -72 ? 2 : 1;
}

std::string bandName(int frequency)
{
    if (frequency >= 5925)
        return "6 GHz";
    if (frequency >= 4900)
        return "5 GHz";
    return frequency > 0 ? "2.4 GHz" : "";
}

std::string securityName(std::string_view keyManagement)
{
    if (contains(keyManagement, "SAE"))
        return "WPA3";
    if (contains(keyManagement, "WPA2") || contains(keyManagement, "PSK-SHA256"))
        return "WPA2";
    if (contains(keyManagement, "WPA"))
        return "WPA";
    return contains(keyManagement, "OWE") ? "OWE" : "";
}

std::string passwordProblem(std::string_view security, std::string_view password)
{
    if (security == "enterprise")
        return "Kurumsal (kullanıcı adıyla girilen) ağlar desteklenmiyor";
    if (security == "wep")
        return "Bu ağ eski ve güvensiz WEP kullanıyor, desteklenmiyor";
    if (security != "psk" && security != "sae")
        return {};
    if (password.empty())
        return "Şifre gerekli";
    if (security == "psk" && password.size() < 8)
        return "Şifre en az 8 karakter olmalı";
    if (password.size() > 63)
        return "Şifre en çok 63 karakter olabilir";
    return {};
}

} // namespace ankaros
