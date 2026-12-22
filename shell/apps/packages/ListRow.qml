// Listelerdeki satır: simge, ad, alt bilgi ve sağda düğmeler. progress >= -1 ise düğmelerin önünde
// ilerleme çubuğu görünür (-1: yüzdesi bilinmiyor).
import QtQuick
import QtQuick.Layouts

import Ankaros.UI

Rectangle {
    id: root

    property string title
    property string subtitle
    property int progress: -2
    property string progressLabel
    property alias icon: iconSlot.data
    default property alias actions: actionRow.data

    implicitHeight: 76
    radius: 14
    color: Theme.color.surfaceHover

    RowLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 14

        Item {
            id: iconSlot

            Layout.preferredWidth: 48
            Layout.preferredHeight: 48
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3

            Label {
                Layout.fillWidth: true
                text: root.title
                font.pixelSize: Theme.font.large
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: root.subtitle
                color: Theme.color.textSecondary
                font.pixelSize: Theme.font.small
                elide: Text.ElideRight
            }
        }

        ColumnLayout {
            visible: root.progress >= -1
            Layout.preferredWidth: 160
            Layout.maximumWidth: 160
            spacing: 6

            Rectangle {
                id: track

                Layout.fillWidth: true
                implicitHeight: 6
                radius: 3
                color: Theme.color.surfacePressed
                clip: true

                Rectangle {
                    id: bar

                    readonly property bool unknown: root.progress < 0

                    height: parent.height
                    radius: 3
                    width: unknown ? track.width * 0.3 : track.width * Math.min(root.progress, 100) / 100
                    color: Theme.color.accent

                    // Yüzde bilinmiyorken çubuk gidip gelir
                    SequentialAnimation on x {
                        running: bar.unknown && root.visible && root.progress === -1
                        loops: Animation.Infinite
                        onRunningChanged: if (!running) bar.x = 0

                        NumberAnimation {
                            from: 0
                            to: track.width * 0.7
                            duration: 900
                            easing.type: Easing.InOutQuad
                        }

                        NumberAnimation {
                            from: track.width * 0.7
                            to: 0
                            duration: 900
                            easing.type: Easing.InOutQuad
                        }
                    }
                }
            }

            Label {
                Layout.alignment: Qt.AlignRight
                text: root.progressLabel
                color: Theme.color.textSecondary
                font.pixelSize: Theme.font.caption
            }
        }

        RowLayout {
            id: actionRow

            spacing: 10
        }
    }
}
