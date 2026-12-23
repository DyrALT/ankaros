#include "check.h"
#include "netconfig.h"
#include "wifisettings.h"

using namespace ankaros;

static void parsesConfig()
{
    NetworkConfig config = parseNetworkConfig("mode = static\naddress = 192.168.1.50/24\n"
                                              "gateway = 192.168.1.1\ndns = 1.1.1.1  9.9.9.9\n");
    CHECK_EQ(config.mode, "static");
    CHECK_EQ(config.address, "192.168.1.50/24");
    CHECK_EQ(config.dns.size(), 2u);
    CHECK_EQ(config.dns[1], "9.9.9.9");
    CHECK(validateNetworkConfig(config).empty());
    const NetworkConfig again = parseNetworkConfig(formatNetworkConfig(config));
    CHECK_EQ(again.address, config.address);
    CHECK_EQ(again.gateway, config.gateway);
    CHECK_EQ(again.dns.size(), 2u);

    CHECK_EQ(parseNetworkConfig("").mode, "dhcp");
    CHECK_EQ(parseNetworkConfig(formatNetworkConfig({})).mode, "dhcp");
}

static void validates()
{
    std::string address;
    int prefix = 0;
    CHECK(parseCidr("10.0.2.15/24", address, prefix));
    CHECK_EQ(address, "10.0.2.15");
    CHECK_EQ(prefix, 24);
    CHECK(!parseCidr("10.0.2.15", address, prefix));
    CHECK(!parseCidr("10.0.2.15/33", address, prefix));
    CHECK(!parseCidr("10.0.2.15/", address, prefix));
    CHECK(!parseCidr("10.0.2/24", address, prefix));
    CHECK(!parseCidr("256.1.1.1/24", address, prefix));
    CHECK(!parseCidr("1.1.1.1/2x", address, prefix));
    CHECK(isIPv4("1.1.1.1"));
    CHECK(!isIPv4("1.1.1"));
    CHECK(!isIPv4(""));

    NetworkConfig config;
    config.mode = "static";
    config.address = "192.168.1.50";
    CHECK(!validateNetworkConfig(config).empty());
    config.address = "192.168.1.50/24";
    config.gateway = "x";
    CHECK(!validateNetworkConfig(config).empty());
    config.gateway = "";
    config.dns = {"1.1.1.1", "yok"};
    CHECK(!validateNetworkConfig(config).empty());
    config.mode = "pppoe";
    CHECK(!validateNetworkConfig(config).empty());
}

static void readsKernelState()
{
    const char *route = "Iface\tDestination\tGateway \tFlags\tRefCnt\tUse\tMetric\tMask\n"
                        "eth0\t00000000\t0202000A\t0003\t0\t0\t0\t00000000\n"
                        "eth0\t0002000A\t00000000\t0001\t0\t0\t0\t00FFFFFF\n";
    CHECK_EQ(defaultGateway(route, "eth0"), "10.0.2.2");
    CHECK_EQ(defaultGateway(route, "eth1"), "");
    CHECK_EQ(defaultGateway("", "eth0"), "");

    // Her arayüz yalnızca kendi satırlarını görür ve değiştirir
    const std::string resolv = "search lan # eth0\nnameserver 10.0.2.3 # eth0\n"
                               "nameserver 192.168.1.1 # wlan0\n";
    CHECK_EQ(nameservers(resolv, "eth0").size(), 1u);
    CHECK_EQ(nameservers(resolv, "eth0")[0], "10.0.2.3");
    CHECK_EQ(updateResolvConf(resolv, "eth0", {}), "nameserver 192.168.1.1 # wlan0\n");
    const std::string updated = updateResolvConf(resolv, "wlan0", {"1.1.1.1", "9.9.9.9"});
    CHECK_EQ(joinWords(nameservers(updated, "wlan0")), "1.1.1.1 9.9.9.9");
    CHECK_EQ(joinWords(nameservers(updated, "eth0")), "10.0.2.3");
    CHECK_EQ(updateResolvConf("nameserver 192.168.1.1 # wlan0\n", "eth0", {"1.1.1.1"}, true),
             "nameserver 1.1.1.1 # eth0\nnameserver 192.168.1.1 # wlan0\n");
}

static void wifiSettings()
{
    WifiSettings settings;
    SavedNetwork home;
    home.ssid = "Ev # \xc4\xb0\t";
    home.security = "psk";
    home.password = " bo\xc5\x9fluklu # şifre ";
    home.ip.mode = "static";
    home.ip.address = "192.168.1.50/24";
    home.ip.dns = {"1.1.1.1", "9.9.9.9"};
    settings.put(home);
    SavedNetwork cafe;
    cafe.ssid = "Kafe";
    cafe.autoconnect = false;
    settings.put(cafe);
    settings.enabled = false;

    WifiSettings again = parseWifiSettings(formatWifiSettings(settings));
    CHECK(!again.enabled);
    CHECK_EQ(again.networks.size(), 2u);
    const SavedNetwork *read = again.find(home.ssid);
    CHECK(read != nullptr);
    if (read) {
        CHECK_EQ(read->password, home.password);
        CHECK_EQ(read->security, "psk");
        CHECK(read->autoconnect);
        CHECK_EQ(read->ip.address, home.ip.address);
        CHECK_EQ(read->ip.gateway, "");
        CHECK_EQ(read->ip.dns.size(), 2u);
    }
    CHECK(again.find("Kafe") && !again.find("Kafe")->autoconnect);
    again.remove("Kafe");
    CHECK(!again.find("Kafe"));

    // Bozuk kayıtlar atlanır, ayrıntıları önceki ağa yazılmaz
    again = parseWifiSettings("network = 4576\nnetwork = zz\npassword = 41\nnetwork =\n");
    CHECK(again.enabled);
    CHECK_EQ(again.networks.size(), 1u);
    CHECK_EQ(again.networks[0].password, "");
}

static void readsSupplicant()
{
    CHECK_EQ(decodeSsid("Ev \\xc4\\xb0 \\\"a\\\" \\\\"), "Ev \xc4\xb0 \"a\" \\");
    CHECK_EQ(displaySsid("a\tb\nc"), "a b c");

    std::vector<VisibleNetwork> networks;
    const int last = parseBss("id=3\nlevel=-70\nflags=[WPA2-PSK-CCMP][ESS]\nssid=Ev\n====\n"
                              "id=7\nlevel=-50\nflags=[WPA2-PSK-CCMP][ESS]\nssid=Ev\n====\n"
                              "id=8\nlevel=-50\nflags=[ESS]\nssid=\n====\n"
                              "id=9\nlevel=-80\nflags=[ESS]\nssid=Kafe=1\n====\n",
                              networks);
    CHECK_EQ(last, 9);
    CHECK_EQ(networks.size(), 4u);
    networks = mergeNetworks(networks);
    CHECK_EQ(networks.size(), 2u);
    CHECK_EQ(networks[0].level, -50);
    CHECK_EQ(networks[1].ssid, "Kafe=1");
    CHECK_EQ(parseBss("", networks), -1);

    CHECK_EQ(securityFromFlags("[WPA2-PSK+SAE-CCMP][ESS]"), "psk");
    CHECK_EQ(securityFromFlags("[WPA2-SAE-CCMP][SAE-H2E][ESS]"), "sae");
    CHECK_EQ(securityFromFlags("[WPA2-EAP-CCMP][ESS]"), "enterprise");
    CHECK_EQ(securityFromFlags("[WEP][ESS]"), "wep");
    CHECK_EQ(securityFromFlags("[OWE-TRANS-OPEN][ESS]"), "open");
    CHECK_EQ(securityFromFlags("[WPA2-OWE-CCMP][ESS]"), "owe");
    CHECK_EQ(securityFromFlags("[ESS]"), "open");
    CHECK_EQ(securityName("WPA2-PSK"), "WPA2");
    CHECK_EQ(securityName("SAE"), "WPA3");
    CHECK_EQ(securityName("NONE"), "");
    CHECK_EQ(bandName(2412), "2.4 GHz");
    CHECK_EQ(bandName(5180), "5 GHz");
    CHECK_EQ(bandName(5955), "6 GHz");
    CHECK_EQ(signalBars(-40), 3);
    CHECK_EQ(signalBars(-85), 1);

    CHECK(!passwordProblem("psk", "kisa").empty());
    CHECK(!passwordProblem("psk", "").empty());
    CHECK(passwordProblem("psk", "12345678").empty());
    CHECK(passwordProblem("sae", "kisa").empty());
    CHECK(passwordProblem("open", "").empty());
    CHECK(!passwordProblem("enterprise", "12345678").empty());
}

int main()
{
    parsesConfig();
    validates();
    readsKernelState();
    wifiSettings();
    readsSupplicant();
    return check::result("network_test");
}
