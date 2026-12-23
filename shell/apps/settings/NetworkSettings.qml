// Ayarlar › Ağ (Figma: "Faz 2 · Oturum ve Ağ", "Faz 7 · Wi-Fi"). Wi-Fi kartı varsa ağ listesi ve kablolu bağlantı,
// tıklanınca ayrıntıları açılır. Kart yoksa sayfa doğrudan kablolu bağlantının ayrıntılarıdır.
// Ayarı ağ servisi (ankaros-network) uygular, bu sayfa network nesnesini çağırır (bkz. Desktop.network).
import QtQuick
import QtQuick.Layouts

import Ankaros.UI

Item {
    id: root

    property var network: null
    readonly property bool available: network !== null && network.available
    readonly property bool wifiAvailable: available && network.wifiAvailable
    // Açık olan alt sayfa: "", "wired" ya da bir Wi-Fi ağının kimliği
    property string view
    readonly property var viewed: wifiAvailable ? network.wifiNetworks.find(item => item.id === view) ?? null : null
    readonly property bool viewedCurrent: viewed !== null && network.wifiId === view
    // "wired" ya da ağın kimliği: Uygula'nın sonucu hangi sayfaya ait
    property string applying
    readonly property string wiredStatus: !available ? qsTr("Ağ servisine ulaşılamıyor")
        : !network.interfaceName ? qsTr("Ağ kartı yok")
        : !network.carrier ? qsTr("Kablo takılı değil")
        : !network.connected ? qsTr("Bağlanıyor")
        : network.mode === "static" ? qsTr("Bağlı · elle ayarlandı") : qsTr("Bağlı · DHCP")
    readonly property string wiredName: available && network.interfaceName ? qsTr("Kablolu (%1)").arg(network.interfaceName)
                                                                           : qsTr("Kablolu")

    function askPassword(id, name, hidden, message) {
        passwordDialog.title = hidden ? qsTr("Diğer ağ") : qsTr("“%1” ağına bağlan").arg(name);
        passwordForm.hidden = hidden;
        passwordDialog.open = true;
        passwordForm.start(id, message);
    }

    onViewChanged: {
        wiredDetails.reset();
        wifiDetails.reset();
    }

    SettingsPage {
        anchors.fill: parent
        title: root.viewed ? root.viewed.name : root.view === "wired" && root.wifiAvailable ? qsTr("Kablolu") : qsTr("Ağ")
        canGoBack: root.wifiAvailable && (root.viewed !== null || root.view === "wired")
        onBack: root.view = ""

        ColumnLayout {
            Layout.fillWidth: true
            visible: root.wifiAvailable && root.viewed === null && root.view !== "wired"
            spacing: 22

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true

                    SectionTitle {
                        Layout.fillWidth: true
                        text: qsTr("Wi-Fi")
                    }

                    ToggleSwitch {
                        checked: root.wifiAvailable && root.network.wifiEnabled
                        onToggled: checked => root.network.setWifiEnabled(checked)
                    }
                }

                WifiList {
                    id: wifiList

                    Layout.fillWidth: true
                    network: root.network
                    detailed: true
                    maximumListHeight: Math.max(132, root.height - 330)
                    onPasswordNeeded: (item, message) => root.askPassword(item.id, item.name, false, message)
                    onDetailsClicked: item => root.view = item.id
                    onOtherClicked: root.askPassword("", "", true, "")
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10

                SectionTitle {
                    text: qsTr("Kablolu")
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 60
                    radius: 12
                    color: wiredMouse.pressed ? Theme.color.surfacePressed : Theme.color.surfaceHover

                    MouseArea {
                        id: wiredMouse

                        anchors.fill: parent
                        onClicked: root.view = "wired"
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 14
                        spacing: 12

                        Icon {
                            name: "network"
                            size: 18
                        }

                        Column {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                text: root.wiredName
                                font.weight: Font.Medium
                            }

                            Row {
                                spacing: 6

                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 7
                                    height: 7
                                    radius: 3.5
                                    color: root.available && root.network.connected ? Theme.color.windowMaximize
                                                                                    : Theme.color.windowButtonInactive
                                }

                                Label {
                                    text: root.wiredStatus
                                    color: Theme.color.textSecondary
                                    font.pixelSize: Theme.font.caption
                                }
                            }
                        }

                        Icon {
                            name: "chevronRight"
                            size: 14
                            color: Theme.color.textSecondary
                        }
                    }
                }
            }
        }

        ConnectionDetails {
            id: wiredDetails

            visible: !root.wifiAvailable || root.view === "wired"
            available: root.available
            name: root.wiredName
            status: root.wiredStatus
            connected: root.available && root.network.connected
            address: root.available ? root.network.address : ""
            gateway: root.available ? root.network.gateway : ""
            dns: root.available ? root.network.dns : ""
            mac: root.available ? root.network.mac : ""
            configMode: root.available ? root.network.mode : "dhcp"
            configAddress: root.available ? root.network.configAddress : ""
            configGateway: root.available ? root.network.configGateway : ""
            configDns: root.available ? root.network.configDns : ""
            onApplyRequested: (mode, address, gateway, dns) => {
                root.applying = "wired";
                root.network.apply(mode, address, gateway, dns);
            }
        }

        ConnectionDetails {
            id: wifiDetails

            visible: root.viewed !== null
            wifi: true
            available: root.viewed !== null
            name: root.viewed ? root.viewed.name : ""
            signalStrength: root.viewed ? root.viewed.signal : 0
            connected: root.viewedCurrent && root.network.wifiConnected
            status: connected ? [qsTr("Bağlı"), [root.network.wifiBand, root.network.wifiSecurity]
                    .filter(part => part.length > 0).join(", ")].filter(part => part.length > 0).join(" · ")
                : root.viewedCurrent ? qsTr("Bağlanıyor") : qsTr("Bağlı değil")
            address: root.viewedCurrent ? root.network.wifiAddress : ""
            gateway: root.viewedCurrent ? root.network.wifiGateway : ""
            dns: root.viewedCurrent ? root.network.wifiDns : ""
            mac: root.wifiAvailable ? root.network.wifiMac : ""
            configMode: root.viewed ? root.viewed.mode : "dhcp"
            configAddress: root.viewed ? root.viewed.address : ""
            configGateway: root.viewed ? root.viewed.gateway : ""
            configDns: root.viewed ? root.viewed.dns : ""
            autoconnect: root.viewed !== null && root.viewed.autoconnect
            onApplyRequested: (mode, address, gateway, dns) => {
                root.applying = root.view;
                root.network.applyWifi(root.view, mode, address, gateway, dns);
            }
            onAutoconnectRequested: checked => root.network.setWifiAutoconnect(root.view, checked)
            onForgetRequested: {
                const id = root.view;
                root.view = "";
                root.network.forgetWifi(id);
            }
        }
    }

    ModalDialog {
        id: passwordDialog

        WifiPasswordForm {
            id: passwordForm

            Layout.fillWidth: true
            network: root.network
            onFinished: passwordDialog.open = false
        }
    }

    Connections {
        target: root.network
        ignoreUnknownSignals: true

        function onApplied() {
            (root.applying === "wired" ? wiredDetails : wifiDetails).reset();
        }

        function onApplyFailed(message: string) {
            (root.applying === "wired" ? wiredDetails : wifiDetails).failed(message);
        }
    }
}
