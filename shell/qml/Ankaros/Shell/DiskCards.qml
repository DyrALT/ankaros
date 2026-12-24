// Takılan ve çıkarılan USB bellekler (Figma: "Faz 7 · Dosya açma"): alt çubuğun üstünde, sağda kartlar.
// Yeni takılan belleği de bu bağlar: ekran kilitliyken takılan, kilit açılınca bağlanır.
pragma ComponentBehavior: Bound

import QtQuick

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

        NoticeCard {
            id: card

            required property string volume
            required property string kind
            required property string path

            width: root.width
            action: kind === "mounted" ? qsTr("Aç") : ""
            // Yazma sürerken kart kalır
            expires: kind !== "ejecting"
            onDismissed: root.hide(volume)
            onActionClicked: {
                root.openRequested(path);
                root.hide(volume);
            }

            Icon {
                name: "usb"
                size: 22
            }
        }
    }
}
