// Bir bağlantının ayrıntıları ve IP ayarı: kablolu ağ ya da bir Wi-Fi ağı (Figma: "Faz 2 · Oturum ve Ağ",
// "Faz 7 · Wi-Fi"). Ayarı ağ servisi uygular: sayfa applyRequested ile ister, sonucu applied ve failed ile alır.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.UI

ColumnLayout {
    id: root

    property bool available: false
    property string name
    property string status
    property bool connected: false
    property bool wifi: false
    property int signalStrength: 3
    // Bağlantının o anki değerleri
    property string address
    property string gateway
    property string dns
    property string mac
    // Kayıtlı ayar
    property string configMode: "dhcp"
    property string configAddress
    property string configGateway
    property string configDns
    property bool autoconnect: true

    signal applyRequested(string mode, string address, string gateway, string dns)
    signal forgetRequested
    signal autoconnectRequested(bool autoconnect)

    // Seçili yöntem. Ağ servisindeki ayardan başlar, Uygula'ya basılana kadar yalnızca bu sayfada değişir.
    property string mode: configMode
    readonly property bool manual: mode === "static"
    readonly property bool dirty: available && (mode !== configMode
        || (manual && (root.addressField.text !== configAddress
                       || root.gatewayField.text !== configGateway
                       || root.dnsField.text !== configDns)))
    property string message
    readonly property InputField addressField: addressRow.field
    readonly property InputField gatewayField: gatewayRow.field
    readonly property InputField dnsField: dnsRow.field

    function reset() {
        root.message = "";
        root.mode = Qt.binding(() => root.configMode);
        root.addressField.text = root.configAddress;
        root.gatewayField.text = root.configGateway;
        root.dnsField.text = root.configDns;
    }

    function failed(message) {
        root.message = message;
    }

    // Kayıtlı ayar servisten sonradan gelir ya da Uygula ile değişir
    onConfigModeChanged: reset()
    onConfigAddressChanged: reset()
    onConfigGatewayChanged: reset()
    onConfigDnsChanged: reset()

    Layout.fillWidth: true
    spacing: 22

    component InfoRow: RowLayout {
        property alias label: rowLabel.text
        property alias value: rowValue.text

        Layout.fillWidth: true
        spacing: Theme.spacing.sm

        Label {
            id: rowLabel

            Layout.preferredWidth: 120
            color: Theme.color.textSecondary
            font.pixelSize: Theme.font.small
        }

        Label {
            id: rowValue

            Layout.fillWidth: true
            font.pixelSize: Theme.font.small
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }

    component FieldRow: RowLayout {
        property alias label: fieldLabel.text
        property alias field: rowField

        spacing: Theme.spacing.lg

        Label {
            id: fieldLabel

            Layout.preferredWidth: 120
            font.weight: Font.Medium
            opacity: rowField.enabled ? 1 : 0.55
        }

        InputField {
            id: rowField

            enabled: root.manual
        }
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: card.implicitHeight + 28
        radius: 14
        color: Theme.color.surfaceHover

        ColumnLayout {
            id: card

            anchors.fill: parent
            anchors.margins: 14
            spacing: 12

            RowLayout {
                spacing: 12

                Rectangle {
                    implicitWidth: 40
                    implicitHeight: 40
                    radius: 10
                    color: Theme.color.surfaceWindow

                    Icon {
                        anchors.centerIn: parent
                        visible: !root.wifi
                        name: "network"
                        size: 20
                    }

                    WifiIcon {
                        anchors.centerIn: parent
                        visible: root.wifi
                        bars: root.signalStrength
                        size: 20
                    }
                }

                Column {
                    Layout.fillWidth: true
                    spacing: 3

                    Label {
                        width: parent.width
                        text: root.name
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font.pixelSize: Theme.font.large
                        font.weight: Font.DemiBold
                    }

                    Row {
                        spacing: 6

                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 8
                            height: 8
                            radius: 4
                            color: root.connected ? Theme.color.windowMaximize
                                                                            : Theme.color.windowButtonInactive
                        }

                        Label {
                            text: root.status
                            color: Theme.color.textSecondary
                            font.pixelSize: Theme.font.caption
                            font.weight: Font.Medium
                        }
                    }
                }

                PushButton {
                    visible: root.wifi
                    primary: false
                    text: qsTr("Ağı unut")
                    onClicked: root.forgetRequested()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: Theme.color.border
            }

            InfoRow {
                label: qsTr("IP adresi")
                value: root.address || "-"
            }

            InfoRow {
                label: qsTr("Ağ geçidi")
                value: root.gateway || "-"
            }

            InfoRow {
                label: qsTr("DNS")
                value: root.dns || "-"
            }

            InfoRow {
                label: qsTr("MAC adresi")
                value: root.mac || "-"
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.wifi

        SettingLabel {
            Layout.fillWidth: true
            text: qsTr("Kendiliğinden bağlan")
        }

        ToggleSwitch {
            checked: root.autoconnect
            onToggled: checked => root.autoconnectRequested(checked)
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 10

        SectionTitle {
            text: qsTr("IP ayarı")
        }

        RowLayout {
            Layout.fillWidth: true

            SettingLabel {
                Layout.fillWidth: true
                text: qsTr("Yöntem")
                info: qsTr("Otomatik: adres, ağ geçidi ve DNS ağdaki DHCP sunucusundan alınır. Elle: bunları siz girersiniz.")
            }

            SegmentedControl {
                options: [{ value: "dhcp", label: qsTr("Otomatik (DHCP)") }, { value: "static", label: qsTr("Elle") }]
                value: root.mode
                segmentWidth: 64
                onSelected: value => {
                    root.message = "";
                    root.mode = value;
                    // Elle'ye geçince alanlar o anki adreslerle dolar, kullanıcı yalnızca değiştirir
                    if (value === "static" && root.addressField.text === "" && root.available) {
                        root.addressField.text = root.address;
                        root.gatewayField.text = root.gateway;
                        root.dnsField.text = root.dns;
                    }
                }
            }
        }

        FieldRow {
            id: addressRow

            label: qsTr("Adres")
        }

        FieldRow {
            id: gatewayRow

            label: qsTr("Ağ geçidi")
        }

        FieldRow {
            id: dnsRow

            label: qsTr("DNS")
        }

        RowLayout {
            visible: root.dirty || root.message.length > 0
            spacing: Theme.spacing.sm

            Item {
                Layout.preferredWidth: 120 + Theme.spacing.lg - Theme.spacing.sm
            }

            PushButton {
                visible: root.dirty
                text: qsTr("Uygula")
                onClicked: {
                    root.message = "";
                    root.applyRequested(root.mode, root.addressField.text.trim(), root.gatewayField.text.trim(),
                                        root.dnsField.text.trim());
                }
            }

            PushButton {
                visible: root.dirty
                primary: false
                text: qsTr("Vazgeç")
                onClicked: root.reset()
            }

            Label {
                visible: root.message.length > 0
                text: root.message
                color: Theme.color.windowClose
                font.weight: Font.Medium
            }
        }
    }

    // DHCP seçiliyken alanlar o anki değerleri soluk olarak gösterir
    Binding {
        target: root.addressField
        property: "text"
        value: root.address
        when: !root.manual
    }

    Binding {
        target: root.gatewayField
        property: "text"
        value: root.gateway
        when: !root.manual
    }

    Binding {
        target: root.dnsField
        property: "text"
        value: root.dns
        when: !root.manual
    }

    Component.onCompleted: {
        if (manual)
            reset();
    }
}
