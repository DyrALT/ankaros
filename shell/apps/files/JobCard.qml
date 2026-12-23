// Süren kopyalama ya da taşımanın ilerlemesi. Yüzde bilinmiyorsa (-1) yalnızca başlık görünür.
import QtQuick

import Ankaros.Files
import Ankaros.UI

Rectangle {
    id: root

    readonly property var job: FileManager.job
    readonly property int percent: job.percent ?? -1

    visible: job.title !== undefined
    width: 300
    height: percent >= 0 ? 58 : 42
    radius: 14
    color: Theme.color.surfaceSidebar
    border.color: Theme.color.border

    Label {
        x: 14
        y: 13
        width: parent.width - 110
        text: root.job.title ?? ""
        elide: Text.ElideRight
        font.weight: Font.DemiBold
    }

    Label {
        anchors.right: cancel.left
        anchors.rightMargin: 6
        y: 14
        visible: root.percent >= 0
        text: "%" + root.percent
        color: Theme.color.textSecondary
        font.pixelSize: Theme.font.small
    }

    HoverButton {
        id: cancel

        anchors.right: parent.right
        anchors.rightMargin: 8
        y: 9
        width: 24
        height: 24
        radius: 12
        onClicked: FileManager.cancelJob()

        Icon {
            anchors.centerIn: parent
            name: "close"
            size: 13
        }
    }

    Rectangle {
        x: 14
        y: 40
        visible: root.percent >= 0
        width: parent.width - 28
        height: 4
        radius: 2
        color: Theme.color.surfacePressed

        Rectangle {
            width: parent.width * Math.max(0, root.percent) / 100
            height: parent.height
            radius: 2
            color: Theme.color.accent
        }
    }
}
