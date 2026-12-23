// Mağazadaki bir uygulamanın sayfası: tanıtımı, sürümü, boyutu ve "Kur".
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.System
import Ankaros.UI
import "Format.js" as Format

Item {
    id: root

    property var entry: ({})
    property bool canInstall: true
    // Depodan okunan bilgiler, yalnızca bu uygulamanınkiler
    readonly property var details: StoreCatalog.details.package === entry.package ? StoreCatalog.details : ({})
    readonly property var debian: Packages.layers.find(item => item.id === "debian") ?? null
    readonly property var installed: Packages.apps.find(app => app.layerId === "debian"
                                                        && app.package === root.entry.package) ?? null
    readonly property var job: Packages.job
    readonly property bool installing: job.kind === "depo-kur" && job.name === entry.id
    readonly property bool removing: job.kind === "kaldir" && job.name === "debian/" + entry.package
    readonly property var rows: [
        { label: qsTr("İçindekiler"), value: entry.contents ?? "" },
        { label: qsTr("Sürüm"), value: Format.version(installed?.version ?? details.version) },
        { label: qsTr("İndirme"), value: installed ? "" : Format.size(1024 * (details.download ?? entry.download ?? 0)) },
        { label: qsTr("Diskte"), value: installed ? "" : Format.size(1024 * (details.disk ?? entry.disk ?? 0)) },
        { label: qsTr("Kaynak"), value: debian?.title ?? "",
          info: debian?.installed ? qsTr("Uygulama Debian'ın deposundan gelir ve onun dosyalarıyla çalışır.")
                                 : qsTr("Uygulama Debian'ın deposundan gelir ve onun dosyalarıyla çalışır. İlk kurulumda Debian da indirilir (diskte %1).").arg(Format.layerSize("debian")) },
        { label: qsTr("Lisans"), value: entry.license ?? "" }
    ].filter(row => row.value.length > 0)

    signal backRequested
    signal installRequested
    signal removeRequested(app: var)

    Flickable {
        anchors.fill: parent
        clip: true
        contentHeight: content.implicitHeight + 2 * Theme.spacing.xl
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: content

            x: 32
            y: Theme.spacing.xl
            width: parent.width - 64
            spacing: Theme.spacing.lg

            Rectangle {
                Layout.preferredWidth: 34
                Layout.preferredHeight: 34
                radius: 10
                color: back.containsMouse ? Theme.color.surfacePressed : Theme.color.surfaceHover

                Icon {
                    anchors.centerIn: parent
                    name: "chevronLeft"
                    size: 16
                    color: Theme.color.textPrimary
                }

                MouseArea {
                    id: back

                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: root.backRequested()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 18

                StoreIcon {
                    size: 72
                    entry: root.entry
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Label {
                        Layout.fillWidth: true
                        text: root.entry.name ?? ""
                        font.pixelSize: Theme.font.title
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        text: root.installing || root.removing
                            ? Format.join([root.job.stage, root.job.percent >= 0 ? "%" + root.job.percent : "",
                                           Format.step(root.job)])
                            : root.entry.publisher ?? ""
                        color: Theme.color.textSecondary
                        elide: Text.ElideRight
                    }
                }

                PushButton {
                    visible: root.installing
                    primary: false
                    text: qsTr("Durdur")
                    enabled: root.job.stoppable ?? false
                    onClicked: Packages.stop()
                }

                PushButton {
                    visible: root.installed !== null && !root.removing && !root.installing
                    primary: false
                    text: qsTr("Kaldır")
                    enabled: root.canInstall
                    onClicked: root.removeRequested(root.installed)
                }

                PushButton {
                    visible: (root.installed?.launchable ?? false) && !root.removing && !root.installing
                    text: qsTr("Aç")
                    onClicked: Packages.launch(AppCatalog.command(root.installed.name))
                }

                PushButton {
                    visible: root.installed === null && !root.installing
                    text: qsTr("Kur")
                    enabled: root.canInstall
                    onClicked: root.installRequested()
                }
            }

            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: root.entry.description ?? root.details.description ?? root.entry.kind ?? ""
                font.pixelSize: Theme.font.large
                lineHeight: 1.35
                wrapMode: Text.Wrap
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: table.implicitHeight + 8
                radius: 14
                color: Theme.color.surfaceHover

                Column {
                    id: table

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.topMargin: 4
                    anchors.leftMargin: Theme.spacing.lg
                    anchors.rightMargin: Theme.spacing.lg

                    Repeater {
                        model: root.rows

                        Item {
                            id: row

                            required property var modelData
                            required property int index

                            width: table.width
                            height: 39

                            Rectangle {
                                width: parent.width
                                height: 1
                                visible: row.index > 0
                                color: Theme.color.border
                            }

                            RowLayout {
                                anchors.fill: parent

                                SettingLabel {
                                    Layout.fillWidth: true
                                    text: row.modelData.label
                                    info: row.modelData.info ?? ""
                                }

                                Label {
                                    text: row.modelData.value
                                    font.weight: Font.Medium
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
