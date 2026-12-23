// Alt çubuktaki durum simgelerine tıklanınca açılan hızlı ayarlar (Figma: Hızlı ayarlar): ağ ve koyu tema
// kutucukları (Wi-Fi kartı varsa ağ kutucuğu panelin içinde ağ listesini açar), ses kaydırıcısı (ses
// aygıtı varsa), kullanıcı, kilitleme, Ayarlar ve güç düğmeleri.
// Yalnızca gerçekten çalışan ayarlar konur, bildirimler henüz yok.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.UI

GlassPanel {
    id: root

    property bool open: false
    property string userName
    // Desktop.network (null ise ağ bilinmiyor)
    property var network: null
    // Desktop.audio (null ya da available false ise kaydırıcı görünmez)
    property var audio: null

    // Panelde ne görünüyor: "" (kutucuklar), "wifi" (ağ listesi) ya da "password" (şifre)
    property string view

    signal networkClicked
    signal settingsClicked
    signal lockRequested
    signal logoutRequested
    signal rebootRequested
    signal poweroffRequested

    implicitWidth: 380
    implicitHeight: (root.view === "" ? column : wifiView).implicitHeight + 2 * Theme.spacing.lg
    radius: Theme.radius.lg
    visible: opacity > 0
    opacity: open ? 1 : 0
    transform: Translate {
        y: root.open ? 0 : 12

        Behavior on y {
            NumberAnimation { duration: Theme.motion.normal; easing.type: Theme.motion.easing }
        }
    }

    Behavior on opacity {
        NumberAnimation { duration: Theme.motion.normal; easing.type: Theme.motion.easing }
    }

    onOpenChanged: {
        powerMenu.opacity = 0;
        root.view = "";
    }

    // Paneldeki tıklamalar arkadaki "dışarı tıklayınca kapat" alanına ulaşmasın
    MouseArea {
        anchors.fill: parent
    }

    // Açık ya da kapalı bir ayarı gösteren kutucuk. Açıkken vurgu renginde.
    component Tile: Rectangle {
        id: tile

        property string icon
        property string title
        property string subtitle
        property bool on: false
        // Ayrıntı sayfası varsa sağda ok
        property bool more: false

        signal clicked

        Layout.fillWidth: true
        Layout.preferredHeight: 56
        radius: Theme.radius.md
        color: on ? (tileMouse.pressed ? Qt.darker(Theme.color.accent, 1.1) : Theme.color.accent)
                  : tileMouse.pressed || tileMouse.containsMouse ? Theme.color.surfacePressed : Theme.color.surfaceHover

        Behavior on color {
            ColorAnimation { duration: Theme.motion.fast }
        }

        MouseArea {
            id: tileMouse

            anchors.fill: parent
            hoverEnabled: true
            onClicked: tile.clicked()
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            spacing: 10

            Rectangle {
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
                radius: 16
                color: tile.on ? Qt.rgba(1, 1, 1, 0.2) : Theme.color.surfaceHover

                Icon {
                    anchors.centerIn: parent
                    name: tile.icon
                    size: 16
                    color: tile.on ? Theme.color.textOnAccent : Theme.color.textPrimary
                }
            }

            Column {
                Layout.fillWidth: true
                spacing: 1

                Label {
                    width: parent.width
                    text: tile.title
                    color: tile.on ? Theme.color.textOnAccent : Theme.color.textPrimary
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Label {
                    width: parent.width
                    text: tile.subtitle
                    color: tile.on ? Qt.alpha(Theme.color.textOnAccent, 0.85) : Theme.color.textSecondary
                    font.pixelSize: Theme.font.caption
                    elide: Text.ElideRight
                }
            }

            Icon {
                visible: tile.more
                name: "chevronRight"
                size: 14
                color: tile.on ? Theme.color.textOnAccent : Theme.color.textSecondary
            }
        }
    }

    component RoundButton: HoverButton {
        Layout.preferredWidth: 34
        Layout.preferredHeight: 34
        radius: 17
        restColor: Theme.color.surfaceHover
    }

    ColumnLayout {
        id: column

        visible: root.view === ""
        x: Theme.spacing.lg
        y: Theme.spacing.lg
        width: root.width - 2 * Theme.spacing.lg
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Tile {
                readonly property bool wired: root.network !== null && root.network.connected
                readonly property bool wifi: root.network !== null && root.network.wifiAvailable && !wired
                readonly property bool connected: wired || (wifi && root.network.wifiConnected)

                icon: wifi ? "wifi" : "network"
                title: wifi ? qsTr("Wi-Fi") : qsTr("Ağ")
                subtitle: wifi ? (root.network.wifiConnected ? root.network.wifiName
                        : root.network.wifiState === "connecting" ? qsTr("Bağlanıyor")
                        : root.network.wifiEnabled ? qsTr("Bağlı değil") : qsTr("Kapalı"))
                    : !root.network || !root.network.available ? qsTr("Ulaşılamıyor")
                    : !root.network.carrier ? qsTr("Kablo takılı değil")
                    : connected ? qsTr("Kablolu · bağlı") : qsTr("Bağlanıyor")
                on: connected
                more: true
                onClicked: {
                    if (root.network && root.network.wifiAvailable)
                        root.view = "wifi";
                    else
                        root.networkClicked();
                }
            }

            Tile {
                icon: "moon"
                title: qsTr("Koyu tema")
                subtitle: Appearance.darkMode ? qsTr("Açık") : qsTr("Kapalı")
                on: Appearance.darkMode
                onClicked: Appearance.darkMode = !Appearance.darkMode
            }
        }

        // Ses: sessiz düğmesi ve düzey kaydırıcısı. Sürüklerken düzey anında uygulanır.
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            visible: root.audio !== null && root.audio.available

            RoundButton {
                checked: root.audio !== null && root.audio.muted
                onClicked: root.audio.toggleMuted()

                Icon {
                    anchors.centerIn: parent
                    name: root.audio ? root.audio.icon : "volume3"
                    size: 16
                }
            }

            Item {
                id: slider

                // Düzey başka bir uygulamayla %100'ü aşabilir (wpctl 150'ye kadar okur): dolgu ve topuk çubukta
                // kalsın diye konum 0-1 arasına kısılır, etiket gerçek düzeyi gösterir.
                readonly property real fraction: root.audio ? Math.max(0, Math.min(1, root.audio.volume / 100)) : 0
                // Topuğun merkezi çubuğun iki ucundan topuk yarıçapı kadar içeride gezer: dolgu ve topuk
                // aynı noktada biter (dolgu topuğun yanından taşmaz), tıklanan nokta topuğun merkezi olur.
                readonly property real knobSize: 16
                readonly property real travel: Math.max(1, width - knobSize)

                Layout.fillWidth: true
                Layout.preferredHeight: 34

                function setFromX(x) {
                    root.audio.volume = Math.round(Math.max(0, Math.min(1, (x - knobSize / 2) / travel)) * 100);
                }

                Rectangle {
                    id: track

                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    height: 6
                    radius: 3
                    color: Theme.color.surfaceHover

                    Rectangle {
                        width: slider.fraction * slider.travel + slider.knobSize / 2
                        height: parent.height
                        radius: 3
                        color: root.audio && root.audio.muted ? Theme.color.textSecondary : Theme.color.accent
                    }
                }

                Rectangle {
                    x: slider.fraction * slider.travel
                    anchors.verticalCenter: parent.verticalCenter
                    width: slider.knobSize
                    height: slider.knobSize
                    radius: slider.knobSize / 2
                    color: "white"
                    border.width: 1
                    border.color: Qt.alpha(Theme.color.textPrimary, 0.2)
                }

                MouseArea {
                    anchors.fill: parent
                    onPressed: mouse => slider.setFromX(mouse.x)
                    onPositionChanged: mouse => slider.setFromX(mouse.x)
                }
            }

            Label {
                Layout.preferredWidth: 34
                horizontalAlignment: Text.AlignRight
                text: root.audio ? qsTr("%%1").arg(root.audio.muted ? 0 : root.audio.volume) : ""
                color: Theme.color.textSecondary
                font.pixelSize: Theme.font.caption
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Avatar {
                name: root.userName
                size: 28
            }

            Label {
                Layout.fillWidth: true
                text: root.userName
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            RoundButton {
                onClicked: root.lockRequested()

                Icon {
                    anchors.centerIn: parent
                    name: "lock"
                    size: 16
                }
            }

            RoundButton {
                onClicked: root.settingsClicked()

                AppIcon {
                    anchors.centerIn: parent
                    app: "Ayarlar"
                    size: 22
                }
            }

            RoundButton {
                checked: powerMenu.opacity > 0
                onClicked: powerMenu.opacity = powerMenu.opacity > 0 ? 0 : 1

                Icon {
                    anchors.centerIn: parent
                    name: "power"
                    size: 16
                }
            }
        }
    }

    // Wi-Fi ağları ve şifre (Figma: "Hızlı ayarlar › Wi-Fi listesi")
    ColumnLayout {
        id: wifiView

        visible: root.view !== ""
        x: Theme.spacing.lg
        y: Theme.spacing.lg
        width: root.width - 2 * Theme.spacing.lg
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            HoverButton {
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                Layout.leftMargin: -4
                onClicked: root.view = root.view === "password" ? "wifi" : ""

                Icon {
                    anchors.centerIn: parent
                    name: "chevronLeft"
                    size: 18
                }
            }

            Label {
                id: wifiTitle

                property string networkName

                Layout.fillWidth: true
                text: root.view === "password" ? networkName : qsTr("Wi-Fi")
                textFormat: Text.PlainText
                font.pixelSize: Theme.font.large
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            ToggleSwitch {
                visible: root.view === "wifi"
                checked: root.network !== null && root.network.wifiEnabled
                onToggled: checked => root.network.setWifiEnabled(checked)
            }
        }

        WifiList {
            Layout.fillWidth: true
            visible: root.open && root.view === "wifi"
            network: root.network
            onPasswordNeeded: (item, message) => {
                if (!root.open)
                    return;
                wifiTitle.networkName = item.name;
                root.view = "password";
                wifiPassword.start(item.id, message);
            }
        }

        WifiPasswordForm {
            id: wifiPassword

            Layout.fillWidth: true
            visible: root.view === "password"
            network: root.network
            onFinished: root.view = "wifi"
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 36
            visible: root.view === "wifi"
            radius: Theme.radius.sm
            color: settingsMouse.pressed ? Theme.color.surfacePressed
                                         : settingsMouse.containsMouse ? Theme.color.surfaceHover : "transparent"

            Label {
                anchors.verticalCenter: parent.verticalCenter
                x: 14
                text: qsTr("Ağ ayarları")
                font.weight: Font.Medium
            }

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: parent.right
                anchors.rightMargin: 14
                name: "chevronRight"
                size: 14
                color: Theme.color.textSecondary
            }

            MouseArea {
                id: settingsMouse

                anchors.fill: parent
                hoverEnabled: true
                onClicked: root.networkClicked()
            }
        }
    }

    PowerMenu {
        id: powerMenu

        x: parent.width - width
        y: -height - Theme.spacing.sm
        opacity: 0
        onLockRequested: root.lockRequested()
        onLogoutRequested: root.logoutRequested()
        onRebootRequested: root.rebootRequested()
        onPoweroffRequested: root.poweroffRequested()
    }
}
