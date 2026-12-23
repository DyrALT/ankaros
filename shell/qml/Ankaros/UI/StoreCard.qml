// Mağaza kartı (Figma: Mağaza kartı): Paket Merkezi › Keşfet'te ve ilk açılış ekranında bir uygulama.
// Ankaros.UI servisleri bilmediği için uygulamanın bilgisi (StoreCatalog) ve paketlerin durumu
// (Packages) dışarıdan verilir.
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    // { id, name, kind, package, repo }
    property var entry: ({})
    // Packages: apps ve job
    property var packages: null
    // Seçim kipi: düğme yerine seçim kutusu
    property bool selectable: false
    property bool selected: false
    // "Kur" gösterilsin mi (ilk açılışta kurulurken gösterilmez)
    property bool canInstall: true
    property bool installEnabled: true

    readonly property var job: packages?.job ?? ({})
    readonly property var installed: packages?.apps.find(app => app.layerId === "debian"
                                                         && app.package === root.entry.package) ?? null
    readonly property bool installing: job.kind === "depo-kur" && job.name === entry.id
    readonly property bool removing: job.kind === "kaldir" && job.name === "debian/" + entry.package
    readonly property bool queued: job.kind === "depo-kur" && (job.remaining ?? []).includes(entry.id)
    // İşin bütün aşamaları birlikte
    readonly property int percent: job.total > 0
        ? Math.round(((job.step - 1) * 100 + Math.max(0, job.percent)) / job.total) : 0

    signal clicked
    signal installRequested
    signal launchRequested(name: string)

    implicitHeight: 76
    radius: 14
    color: selectable && selected ? Theme.color.accentSoft : Theme.color.surfaceHover
    border.width: selectable && selected ? 1.5 : 0
    border.color: Theme.color.accent

    MouseArea {
        anchors.fill: parent
        onClicked: root.clicked()
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12

        StoreIcon {
            size: 48
            entry: root.entry
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3

            Label {
                Layout.fillWidth: true
                text: root.entry.name ?? ""
                font.pixelSize: Theme.font.large
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Label {
                Layout.fillWidth: true
                visible: !root.installing
                text: root.queued ? qsTr("Sırada") : root.removing ? qsTr("Kaldırılıyor")
                                                                   : root.entry.kind ?? ""
                color: Theme.color.textSecondary
                font.pixelSize: Theme.font.small
                elide: Text.ElideRight
            }

            Rectangle {
                id: track

                Layout.fillWidth: true
                Layout.topMargin: 4
                visible: root.installing
                implicitHeight: 6
                radius: 3
                color: Theme.color.surfacePressed

                Rectangle {
                    height: parent.height
                    width: track.width * Math.min(root.percent, 100) / 100
                    radius: 3
                    color: Theme.color.accent
                }
            }
        }

        Label {
            visible: root.installing
            text: "%" + root.percent
            color: Theme.color.textSecondary
            font.pixelSize: Theme.font.small
        }

        CheckMark {
            visible: root.selectable
            checked: root.selected
        }

        PushButton {
            visible: !root.selectable && root.canInstall && !root.installed && !root.installing
                     && !root.queued
            text: qsTr("Kur")
            enabled: root.installEnabled
            onClicked: root.installRequested()
        }

        PushButton {
            visible: !root.selectable && !root.installing && !root.removing
                     && (root.installed?.launchable ?? false)
            primary: false
            text: qsTr("Aç")
            onClicked: root.launchRequested(root.installed.name)
        }
    }
}
