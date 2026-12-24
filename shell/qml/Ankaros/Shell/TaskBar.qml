// Ekranın altında yüzen tek çubuk: başlat düğmesi, arama, uygulamalar, durum simgeleri ve saat.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.UI

GlassPanel {
    id: root

    // Çubukta gösterilecek uygulamalar (sabitlenmiş ve çalışanlar)
    property var apps: []
    property var running: []
    // Penceresi henüz gelmemiş uygulamalar, son başlatılan en sonda
    property var opening: []
    property string activeApp
    property bool startMenuOpen: false
    // Ağ durumu (Desktop.network). null ise ağ simgesi soluk görünür.
    property var network: null
    // Pil (Desktop.battery). Pil yoksa simgesi görünmez.
    property var battery: null
    // Ses (Desktop.audio). Ses aygıtı yoksa simgesi görünmez.
    property var audio: null
    property bool quickSettingsOpen: false
    property bool calendarOpen: false
    // Ekran kilitli. Balonlar pencerenin en üstüne bağlandığı için kilit ekranının üstünde kalırdı,
    // kilitliyken hiç gösterilmez.
    property bool locked: false

    signal startClicked
    signal searchClicked
    signal appClicked(string app)
    // Durum simgelerine tıklandı (hızlı ayarlar)
    signal statusClicked
    signal clockClicked

    // Uygulamanın simgesinin ortası, sahne koordinatında. Çubukta yoksa çubuğun ortası.
    function iconCenter(app) {
        for (let i = 0; i < taskItems.count; ++i) {
            const item = taskItems.itemAt(i) as TaskItem;
            if (item && item.app === app)
                return item.mapToItem(null, item.width / 2, item.height / 2);
        }
        return mapToItem(null, width / 2, height / 2);
    }

    implicitHeight: Theme.size.taskBar
    radius: 18

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.spacing.sm
        anchors.rightMargin: Theme.spacing.sm
        spacing: Theme.spacing.sm

        HoverButton {
            Layout.preferredWidth: Theme.size.panelButton
            Layout.preferredHeight: Theme.size.panelButton
            restColor: Theme.color.accent
            color: pressed ? Qt.darker(Theme.color.accent, 1.15)
                           : hovered || root.startMenuOpen ? Qt.lighter(Theme.color.accent, 1.08) : restColor
            onClicked: root.startClicked()

            Icon {
                anchors.centerIn: parent
                name: "logo"
                size: 22
                color: Theme.color.textOnAccent
            }
        }

        HoverButton {
            Layout.preferredWidth: 220
            Layout.preferredHeight: 38
            restColor: Theme.color.surfaceHover
            onClicked: root.searchClicked()

            Row {
                anchors.verticalCenter: parent.verticalCenter
                x: Theme.spacing.md
                spacing: Theme.spacing.sm

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "search"
                    size: 15
                    color: Theme.color.textSecondary
                }

                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Ara")
                    color: Theme.color.textSecondary
                }
            }
        }

        Rectangle {
            Layout.preferredWidth: 1
            Layout.preferredHeight: 28
            color: Theme.color.border
        }

        Repeater {
            id: taskItems

            model: root.apps

            TaskItem {
                required property string modelData

                app: modelData
                running: root.running.includes(modelData)
                opening: root.opening.includes(modelData)
                bubbleShown: !root.locked && !root.startMenuOpen && !root.calendarOpen && !root.quickSettingsOpen
                             && root.opening[root.opening.length - 1] === modelData
                active: root.activeApp === modelData
                onClicked: root.appClicked(modelData)
            }
        }

        Item {
            Layout.fillWidth: true
        }

        // Durum simgeleri: tıklayınca hızlı ayarlar açılır. Simgelerin üzerine gelince ayrıntı balonu
        // çıkar, bu yüzden grup HoverButton değil: onun fare alanı simgelerin üstünde kalırdı.
        Rectangle {
            Layout.preferredWidth: trayRow.implicitWidth + 2 * Theme.spacing.md
            Layout.preferredHeight: 34
            radius: Theme.radius.md
            color: trayTap.pressed ? Theme.color.surfacePressed
                 : trayHover.hovered || root.quickSettingsOpen ? Theme.color.surfaceHover : "transparent"

            Behavior on color {
                ColorAnimation { duration: Theme.motion.fast }
            }

            HoverHandler {
                id: trayHover
            }

            TapHandler {
                id: trayTap

                onTapped: root.statusClicked()
            }

            Row {
                id: trayRow

                anchors.centerIn: parent
                spacing: 14

                // Ağ: kablo bağlı değilse ve Wi-Fi kartı varsa Wi-Fi'nin durumu. Bağlantı yoksa soluk.
                Item {
                    id: networkIcon

                    readonly property bool wired: root.network !== null && root.network.connected
                    readonly property bool wifi: root.network !== null && root.network.wifiAvailable && !wired
                    readonly property string status: !root.network || !root.network.available ? qsTr("Ağ servisine ulaşılamıyor")
                        : wired ? qsTr("Kablolu · %1").arg(root.network.address.split("/")[0])
                        : wifi ? (root.network.wifiConnected ? qsTr("%1 · %2").arg(root.network.wifiName)
                                                                   .arg(root.network.wifiAddress.split("/")[0])
                            : root.network.wifiState === "connecting" ? qsTr("Bağlanıyor")
                            : root.network.wifiEnabled ? qsTr("Wi-Fi bağlı değil") : qsTr("Wi-Fi kapalı"))
                        : root.network.carrier ? qsTr("Bağlanıyor") : qsTr("Kablo takılı değil")

                    width: Theme.size.statusIcon
                    height: Theme.size.statusIcon

                    Icon {
                        visible: !networkIcon.wifi
                        name: "network"
                        size: Theme.size.statusIcon
                        opacity: networkIcon.wired ? 1 : 0.4
                    }

                    WifiIcon {
                        visible: networkIcon.wifi
                        bars: networkIcon.wifi && root.network.wifiConnected ? root.network.wifiSignal : 0
                        size: Theme.size.statusIcon
                    }

                    HoverHandler {
                        id: networkHover
                    }

                    Bubble {
                        readonly property point position: networkHover.hovered && parent
                            ? networkIcon.mapToItem(parent, (networkIcon.width - width) / 2, -height - 14)
                            : Qt.point(0, 0)

                        parent: networkIcon.Window.contentItem
                        x: position.x
                        y: position.y
                        shown: networkHover.hovered && !root.locked
                        text: networkIcon.status
                    }
                }

                Icon {
                    id: volumeIcon

                    visible: root.audio !== null && root.audio.available
                    name: root.audio ? root.audio.icon : "volume3"
                    size: Theme.size.statusIcon
                }

                Icon {
                    id: batteryIcon

                    visible: root.battery !== null && root.battery.present
                    name: "battery"
                    size: Theme.size.statusIcon

                    HoverHandler {
                        id: batteryHover
                    }

                    Bubble {
                        readonly property point position: batteryHover.hovered && parent
                            ? batteryIcon.mapToItem(parent, (batteryIcon.width - width) / 2, -height - 14)
                            : Qt.point(0, 0)

                        parent: batteryIcon.Window.contentItem
                        x: position.x
                        y: position.y
                        shown: batteryHover.hovered && !root.locked
                        text: !root.battery ? "" : root.battery.charging
                            ? qsTr("%%1 · şarj oluyor").arg(root.battery.level) : qsTr("%%1").arg(root.battery.level)
                    }
                }
            }
        }

        HoverButton {
            Layout.preferredWidth: clock.implicitWidth + 2 * Theme.spacing.sm
            Layout.preferredHeight: 38
            radius: Theme.radius.md
            checked: root.calendarOpen
            onClicked: root.clockClicked()

            Clock {
                id: clock

                anchors.centerIn: parent
            }
        }
    }
}
