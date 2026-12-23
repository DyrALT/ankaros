// Çevredeki Wi-Fi ağları (Figma: "Faz 7 · Wi-Fi"). Ayarlar › Ağ ve hızlı ayarlar kullanır. Açık ya da kayıtlı
// ağa tıklanınca bağlanır, şifre gerekiyorsa passwordNeeded ile kullanan bileşene haber verir.
pragma ComponentBehavior: Bound

import QtQuick

Rectangle {
    id: root

    // Desktop.network
    property var network: null
    // Kayıtlı ağlarda ayrıntı oku ve en altta "Diğer ağ…"
    property bool detailed: false
    property real maximumListHeight: 280
    // Son bağlanma denemesinin hatası (şifre dışındakiler)
    property string message
    readonly property bool wifiOn: network !== null && network.wifiAvailable && network.wifiEnabled
                                   && !network.wifiBlocked
    // Kapsama dışındaki kayıtlı ağlar listelenmez
    readonly property var networks: wifiOn ? network.wifiNetworks.filter(item => item.signal > 0) : []
    // Bu listeden başlatılan bağlantı
    property var pending: null

    signal passwordNeeded(var network, string message)
    signal detailsClicked(var network)
    signal otherClicked

    function choose(item) {
        root.message = "";
        if (item.id === root.network.wifiId && root.network.wifiConnected) {
            if (root.detailed)
                root.detailsClicked(item);
        } else if (item.secured && !item.saved) {
            root.passwordNeeded(item, "");
        } else {
            root.pending = item;
            root.network.connectWifi(item.id, "");
        }
    }

    implicitHeight: column.implicitHeight + 8
    radius: 12
    color: Theme.color.surfaceHover

    component Entry: Rectangle {
        id: row

        property string title
        property string subtitle
        property bool current: false
        property bool connected: false
        property bool secured: false
        property bool more: false
        default property alias icon: iconSlot.data

        signal clicked
        signal moreClicked

        width: parent ? parent.width : 0
        height: subtitle.length > 0 ? 52 : 40
        opacity: enabled ? 1 : 0.5
        color: mouse.pressed ? Theme.color.surfacePressed
                             : mouse.containsMouse ? Theme.color.surfaceHover : "transparent"

        MouseArea {
            id: mouse

            anchors.fill: parent
            hoverEnabled: true
            onClicked: row.clicked()
        }

        Item {
            id: iconSlot

            anchors.verticalCenter: parent.verticalCenter
            x: 14
            width: 18
            height: 18
        }

        Column {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: iconSlot.right
            anchors.leftMargin: 12
            anchors.right: marks.left
            anchors.rightMargin: 12
            spacing: 2

            Label {
                width: parent.width
                text: row.title
                textFormat: Text.PlainText
                font.weight: row.current ? Font.DemiBold : Font.Medium
                elide: Text.ElideRight
            }

            Row {
                visible: row.subtitle.length > 0
                spacing: 6

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: row.current
                    width: 7
                    height: 7
                    radius: 3.5
                    color: row.connected ? Theme.color.windowMaximize : Theme.color.windowButtonInactive
                }

                Label {
                    text: row.subtitle
                    color: Theme.color.textSecondary
                    font.pixelSize: Theme.font.caption
                }
            }
        }

        Row {
            id: marks

            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: 14
            spacing: 12

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: row.secured
                name: "lock"
                size: 14
                color: Theme.color.textSecondary
            }

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: row.more
                name: "chevronRight"
                size: 14
                color: Theme.color.textSecondary

                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -12
                    onClicked: row.moreClicked()
                }
            }
        }
    }

    Column {
        id: column

        y: 4
        width: root.width

        ListView {
            id: list

            width: parent.width
            height: Math.min(contentHeight, root.maximumListHeight)
            visible: count > 0
            clip: true
            interactive: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds
            model: root.networks

            delegate: Entry {
                id: item

                required property var modelData
                readonly property bool supported: modelData.security !== "enterprise" && modelData.security !== "wep"

                width: list.width
                title: modelData.name
                current: modelData.id === root.network.wifiId
                connected: current && root.network.wifiConnected
                subtitle: !supported ? qsTr("Desteklenmiyor")
                    : !current ? "" : connected ? qsTr("Bağlı") : qsTr("Bağlanıyor")
                secured: modelData.secured
                more: root.detailed && modelData.saved
                enabled: supported
                onClicked: root.choose(modelData)
                onMoreClicked: root.detailsClicked(modelData)

                WifiIcon {
                    bars: item.modelData.signal
                    color: item.connected ? Theme.color.accent : Theme.color.textPrimary
                }
            }
        }

        // Liste boşken: neden boş olduğu
        Item {
            width: parent.width
            height: 40
            visible: list.count === 0

            Label {
                anchors.verticalCenter: parent.verticalCenter
                x: 14
                text: !root.network || !root.network.wifiEnabled ? qsTr("Wi-Fi kapalı")
                    : root.network.wifiBlocked ? qsTr("Bilgisayarın Wi-Fi anahtarı kapalı")
                    : qsTr("Ağ aranıyor…")
                color: Theme.color.textSecondary
            }
        }

        Entry {
            visible: root.detailed && root.wifiOn
            title: qsTr("Diğer ağ…")
            onClicked: root.otherClicked()

            Icon {
                name: "plus"
                size: 18
            }
        }

        Label {
            visible: root.message.length > 0
            width: parent.width - 28
            x: 14
            bottomPadding: 8
            topPadding: 4
            text: root.message
            color: Theme.color.windowClose
            font.weight: Font.Medium
            wrapMode: Text.WordWrap
        }
    }

    // Liste görünürken çevre düzenli taranır
    Timer {
        running: root.visible && root.wifiOn
        interval: 10000
        repeat: true
        triggeredOnStart: true
        onTriggered: root.network.scanWifi()
    }

    Connections {
        target: root.network
        ignoreUnknownSignals: true

        function onWifiConnectFinished(id: string, error: string) {
            const item = root.pending;
            if (!item || item.id !== id)
                return;
            root.pending = null;
            // Kayıtlı şifre artık geçerli değilse yenisi sorulur
            if (error.length > 0 && item.secured)
                root.passwordNeeded(item, error);
            else
                root.message = error;
        }
    }
}
