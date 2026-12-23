// Takılan ve çıkarılan USB bellekler (Figma: "Faz 7 · Dosya açma"): alt çubuğun üstünde, sağda kartlar.
// Yeni takılan belleği de bu bağlar: ekran kilitliyken takılan, kilit açılınca bağlanır.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.Files
import Ankaros.UI

Column {
    id: root

    // Disks (Ankaros.System)
    property var disks: null
    property bool locked: false

    // Görülen bölümler: kimlik -> son bilgisi
    property var known: ({})

    signal openRequested(path: string)

    function update() {
        if (!disks || locked)
            return;
        const next = {};
        const added = [];
        for (const item of disks.volumes) {
            // Listenin öğesi canlıdır, liste değişince o da değişir. Önceki durum için kopyası saklanır.
            const volume = { id: item.id, name: item.name, state: item.state, path: item.path };
            const last = known[volume.id];
            next[volume.id] = volume;
            if (volume.state === "unmounted" && !last)
                added.push(volume.id);
            else if (volume.state === "mounted" && last?.state === "unmounted")
                show(volume, "mounted", qsTr("%1 takıldı").arg(volume.name), FileManager.freeSpace(volume.path));
            else if (volume.state === "mounted" && last?.state === "ejecting")
                hide(volume.id);
            else if (volume.state === "ejecting" && last?.state !== "ejecting")
                show(volume, "ejecting", qsTr("%1 çıkarılıyor").arg(volume.name),
                     qsTr("Henüz çekme, yazma sürüyor"));
            else if (volume.state === "ejected" && last?.state !== "ejected")
                show(volume, "ejected", qsTr("%1 çıkarılabilir").arg(volume.name), "");
        }
        // Çıkarılmadan çekilen belleğin kartı kalmasın, "çıkarılabilir" kendi süresini doldurur
        for (const id in known) {
            if (!next[id] && known[id].state !== "ejected")
                hide(id);
        }
        known = next;
        for (const id of added)
            disks.mount(id);
    }

    function find(id: string): int {
        for (let i = 0; i < cards.count; ++i) {
            if (cards.get(i).volume === id)
                return i;
        }
        return -1;
    }

    function show(volume: var, kind: string, title: string, detail: string) {
        hide(volume.id);
        cards.append({ volume: volume.id, kind: kind, title: title, detail: detail, path: volume.path });
    }

    function hide(id: string) {
        const index = find(id);
        if (index >= 0)
            cards.remove(index);
    }

    width: 360
    spacing: 10
    visible: !locked
    onLockedChanged: update()
    onDisksChanged: update()
    Component.onCompleted: update()

    ListModel {
        id: cards
    }

    Connections {
        target: root.disks
        ignoreUnknownSignals: true

        function onVolumesChanged() {
            root.update();
        }

        function onMountFinished(id: string, error: string) {
            const volume = root.known[id];
            if (error.length > 0 && volume)
                root.show(volume, "failed", qsTr("%1 açılamadı").arg(volume.name), error);
        }
    }

    Repeater {
        model: cards

        Rectangle {
            id: card

            required property string volume
            required property string kind
            required property string title
            required property string detail
            required property string path

            width: root.width
            height: Math.max(64, text.implicitHeight + 24)
            radius: 14
            color: Theme.color.surfaceWindow
            border.color: Theme.color.border

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
            }

            // Yazma sürerken kart kalır
            Timer {
                running: card.kind !== "ejecting" && !hover.hovered
                interval: 8000
                onTriggered: root.hide(card.volume)
            }

            HoverHandler {
                id: hover
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 10
                spacing: 14

                Icon {
                    name: "usb"
                    size: 22
                }

                ColumnLayout {
                    id: text

                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        Layout.fillWidth: true
                        text: card.title
                        textFormat: Text.PlainText
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: card.detail.length > 0
                        text: card.detail
                        color: Theme.color.textSecondary
                        font.pixelSize: Theme.font.small
                        wrapMode: Text.Wrap
                    }
                }

                PushButton {
                    visible: card.kind === "mounted"
                    text: qsTr("Aç")
                    onClicked: {
                        root.openRequested(card.path);
                        root.hide(card.volume);
                    }
                }

                HoverButton {
                    implicitWidth: 28
                    implicitHeight: 28
                    radius: 14
                    onClicked: root.hide(card.volume)

                    Icon {
                        anchors.centerIn: parent
                        name: "close"
                        size: 14
                    }
                }
            }
        }
    }
}
