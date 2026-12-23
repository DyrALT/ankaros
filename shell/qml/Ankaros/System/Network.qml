// Mac önizlemesi için sahte ağ (Ankaros.System). ankaros'ta bunun yerine C++ Network sınıfı
// (network.cpp) ağ servisinden (ankaros-network) gelen gerçek durumu verir. Burada ayar uygulanınca
// değerler biraz gecikmeyle değişir.
pragma Singleton

import QtQuick

QtObject {
    id: root

    readonly property bool available: true
    readonly property string interfaceName: "eth0"
    readonly property bool carrier: true
    readonly property bool connected: true
    property string mode: "dhcp"
    property string configAddress: mode === "static" ? "192.168.1.50/24" : ""
    property string configGateway: mode === "static" ? "192.168.1.1" : ""
    property string configDns: mode === "static" ? "1.1.1.1" : ""
    readonly property string address: mode === "static" ? configAddress : "10.0.2.15/24"
    readonly property string gateway: mode === "static" ? configGateway : "10.0.2.2"
    readonly property string dns: mode === "static" ? configDns : "10.0.2.3"
    readonly property string mac: "52:54:00:12:34:56"

    // Sahte Wi-Fi. Şifreli yeni ağlarda "12345678" dışındaki şifreler yanlış sayılır.
    readonly property bool wifiAvailable: !Qt.application.arguments.includes("--no-wifi")
    property bool wifiEnabled: true
    readonly property bool wifiBlocked: false
    property string wifiId: "Ev-5G"
    property bool wifiBusy: false
    readonly property bool wifiConnected: wifiEnabled && wifiId.length > 0 && !wifiBusy
    readonly property string wifiState: !wifiEnabled ? "off" : wifiBusy ? "connecting"
        : wifiConnected ? "connected" : "disconnected"
    readonly property string wifiName: wifiId
    readonly property int wifiSignal: 3
    readonly property string wifiBand: "5 GHz"
    readonly property string wifiSecurity: "WPA3"
    readonly property string wifiAddress: wifiConnected ? "192.168.1.34/24" : ""
    readonly property string wifiGateway: wifiConnected ? "192.168.1.1" : ""
    readonly property string wifiDns: wifiConnected ? "192.168.1.1" : ""
    readonly property string wifiMac: "52:54:00:ab:cd:ef"
    property var wifiNetworks: [
        fakeNetwork("Ev-5G", 3, "sae", true),
        fakeNetwork("Kızılay Kafe", 3, "open", false),
        fakeNetwork("Komşu_2.4", 2, "psk", false),
        fakeNetwork("TurkTelekom_A1B2", 1, "psk", false),
        fakeNetwork("Üniversite", 1, "enterprise", false)
    ]

    function fakeNetwork(name, bars, security, saved) {
        return { id: name, name: name, signal: bars, security: security, secured: security !== "open", saved: saved,
                 autoconnect: saved, mode: "dhcp", address: "", gateway: "", dns: "" };
    }

    function changeNetwork(id, change) {
        wifiNetworks = wifiNetworks.map(item => item.id === id ? Object.assign({}, item, change) : item);
    }

    function later(interval, action) {
        const timer = Qt.createQmlObject("import QtQuick; Timer {}", root);
        timer.interval = interval;
        timer.triggered.connect(() => {
            action();
            timer.destroy();
        });
        timer.start();
    }

    function setWifiEnabled(enabled) {
        wifiEnabled = enabled;
    }

    function scanWifi() {
    }

    function connectWifi(id, password) {
        const previous = wifiId;
        wifiBusy = true;
        wifiId = id;
        later(1500, () => {
            const wrong = password.length > 0 && password !== "12345678";
            wifiBusy = false;
            if (wrong)
                wifiId = previous;
            else
                changeNetwork(id, { saved: true, autoconnect: true });
            wifiConnectFinished(id, wrong ? qsTr("Şifre yanlış") : "");
        });
    }

    function forgetWifi(id) {
        if (wifiId === id)
            wifiId = "";
        changeNetwork(id, { saved: false });
    }

    function setWifiAutoconnect(id, autoconnect) {
        changeNetwork(id, { autoconnect: autoconnect });
    }

    function applyWifi(id, mode, address, gateway, dns) {
        later(300, () => {
            changeNetwork(id, { mode: mode, address: address, gateway: gateway, dns: dns });
            applied();
        });
    }

    function wifiIdOf(name) {
        return name;
    }

    signal wifiConnectFinished(string id, string error)
    signal applied
    signal applyFailed(string message)

    function apply(newMode, address, gateway, dns) {
        const timer = Qt.createQmlObject("import QtQuick; Timer { interval: 300 }", root);
        timer.triggered.connect(() => {
            if (newMode === "static" && !/^\d+\.\d+\.\d+\.\d+\/\d+$/.test(address)) {
                root.applyFailed(qsTr("Adres 192.168.1.50/24 biçiminde olmalı"));
            } else {
                root.mode = newMode;
                root.configAddress = address;
                root.configGateway = gateway;
                root.configDns = dns;
                root.applied();
            }
            timer.destroy();
        });
        timer.start();
    }
}
