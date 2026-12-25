// Güncelleme bildirimleri (Figma: "Faz 7 · Güncelleme"): alt çubuğun üstünde, sağda tek kart. Yeni sürüm çıkınca,
// yeniden başlatmaya hazır olunca, güncelleme bitince ya da yeni sürüm açılamayınca görünür.
import QtQuick

import Ankaros.UI

Item {
    id: root

    // Updates (Ankaros.System)
    property var updates: null
    property bool locked: false
    readonly property int spacing: 10

    readonly property string notice: {
        if (!updates)
            return "";
        if (updates.updatedVersion.length > 0)
            return "updated|" + updates.updatedVersion;
        // Kendiliğinden inecek sürüm için hazır olunca haber verilir
        if (["ready", "failed"].includes(updates.state) || (updates.state === "available" && !updates.automatic))
            return updates.state + "|" + updates.nextVersion;
        return "";
    }
    readonly property string kind: notice.split("|")[0]
    readonly property string version: notice.split("|")[1] ?? ""
    // Kapatılan bildirim aynı sürüm ve durum için bir daha çıkmaz
    property var dismissed: ({})
    readonly property bool shown: notice.length > 0 && !dismissed[notice] && !locked

    signal rebootRequested
    signal settingsRequested(page: string)

    function dismiss() {
        const wasUpdated = kind === "updated";
        dismissed = Object.assign({}, dismissed, { [notice]: true });
        if (wasUpdated)
            updates.acknowledge();
    }

    width: 400
    height: shown ? card.height : 0
    visible: shown

    NoticeCard {
        id: card

        width: parent.width
        title: ({
                available: qsTr("ankaros %1 çıktı"),
                ready: qsTr("ankaros %1 hazır"),
                failed: qsTr("ankaros %1 açılamadı"),
                updated: qsTr("ankaros güncellendi")
            }[root.kind] ?? "").replace("%1", root.version)
        detail: ({
                available: qsTr("Güncelleme var"),
                ready: qsTr("Güncelleme indi"),
                failed: qsTr("Önceki sürüme dönüldü"),
                updated: qsTr("Sürüm %1").arg(root.version)
            })[root.kind] ?? ""
        action: ({
                available: qsTr("Güncelle"),
                ready: qsTr("Yeniden başlat"),
                failed: qsTr("Ayrıntılar"),
                updated: qsTr("Yenilikler")
            })[root.kind] ?? ""
        primaryAction: root.kind === "available" || root.kind === "ready"
        expires: false
        onDismissed: root.dismiss()
        onActionClicked: {
            const kind = root.kind;
            root.dismiss();
            if (kind === "ready") {
                root.rebootRequested();
                return;
            }
            if (kind === "available")
                root.updates.download();
            root.settingsRequested("update");
        }

        Rectangle {
            width: 26
            height: 26
            radius: 7
            color: Theme.color.accent

            Icon {
                anchors.centerIn: parent
                name: "logo"
                size: 14
                color: Theme.color.textOnAccent
            }
        }
    }
}
