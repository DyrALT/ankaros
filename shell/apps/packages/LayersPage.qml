// Katmanlar: uygulamaların çalıştığı dağıtımlar (docs/katmanlar.md). Servis yalnızca desteklediği
// katmanları bildirir.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.System
import Ankaros.UI
import "Format.js" as Format

Item {
    id: root

    signal actionRequested(kind: string, layer: var)
    signal detailsRequested(failure: var)

    readonly property var job: Packages.job
    readonly property bool busy: job.kind !== undefined || Packages.pending

    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 32
        anchors.rightMargin: 32
        anchors.topMargin: Theme.spacing.xl
        spacing: Theme.spacing.lg

        SettingLabel {
            Layout.preferredHeight: 36
            text: qsTr("Katmanlar")
            font.pixelSize: Theme.font.title
            font.weight: Font.Bold
            info: qsTr("Başka bir dağıtımın uygulamaları, o dağıtımın kendi dosyalarıyla burada çalışır.")
        }

        Repeater {
            model: Packages.layers

            ListRow {
                id: row

                required property var modelData
                // Windows programları servisin değil kullanıcının listesindedir
                readonly property int count: modelData.id === "windows" ? AppCatalog.windowsApps.length
                                                                        : modelData.count
                readonly property bool active: String(root.job.kind ?? "").startsWith("katman-")
                                               && root.job.name === modelData.id
                readonly property bool failed: String(Packages.failure.kind ?? "").startsWith("katman-")
                                               && Packages.failure.target === modelData.id

                Layout.fillWidth: true
                title: modelData.title
                subtitle: active ? root.job.stage
                    : failed ? Format.shortError(Packages.failure.message)
                    : modelData.installed
                        ? Format.join([qsTr("%1 uygulama").arg(count), Format.size(modelData.size)])
                        : qsTr("%1 için").arg(Format.layerFiles(modelData.id))
                progress: active ? root.job.percent : -2
                progressLabel: active ? Format.join([root.job.percent >= 0 ? "%" + root.job.percent : "",
                                                     Format.step(root.job)]) : ""
                icon: Rectangle {
                    width: 48
                    height: 48
                    radius: 12
                    color: ({ fedora: "#3c5a99", windows: "#2a7ab8" })[row.modelData.id] ?? "#b3204a"

                    Label {
                        anchors.centerIn: parent
                        text: row.modelData.title.charAt(0)
                        color: "#ffffff"
                        font.pixelSize: 20
                        font.weight: Font.Bold
                    }
                }

                PushButton {
                    visible: row.active && (root.job.stoppable ?? false)
                    primary: false
                    text: qsTr("Durdur")
                    onClicked: Packages.stop()
                }

                PushButton {
                    visible: row.failed
                    primary: false
                    text: qsTr("Ayrıntılar")
                    onClicked: root.detailsRequested(Packages.failure)
                }

                PushButton {
                    visible: !row.active && row.modelData.installed
                    primary: false
                    text: qsTr("Sil")
                    enabled: !root.busy
                    onClicked: root.actionRequested("katman-sil", row.modelData)
                }

                PushButton {
                    visible: !row.active && row.modelData.installed
                    primary: false
                    text: qsTr("Güncelle")
                    enabled: !root.busy
                    onClicked: root.actionRequested("katman-guncelle", row.modelData)
                }

                PushButton {
                    visible: !row.active && !row.modelData.installed
                    text: qsTr("Kur")
                    enabled: !root.busy
                    onClicked: root.actionRequested("katman-kur", row.modelData)
                }
            }
        }
    }
}
