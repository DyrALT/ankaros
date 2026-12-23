// Izgarada ve masaüstünde bir dosya: simge ve altında adı (Figma: Dosya öğesi). Masaüstünde ad, duvar
// kağıdının üstünde okunsun diye yarı saydam bir zeminde durur.
pragma ComponentBehavior: Bound

import QtQuick

import Ankaros.UI

Rectangle {
    id: root

    property string name
    property string icon
    property bool folder: false
    property bool selected: false
    property bool hovered: false
    // Üstüne dosya sürükleniyor
    property bool dropTarget: false
    property bool onDesktop: false
    property bool renaming: false

    signal renamed(name: string)
    signal renameCancelled

    implicitWidth: 108
    implicitHeight: 100
    radius: Theme.radius.md
    color: selected || dropTarget ? Theme.color.accentSoft
                                  : hovered ? Theme.color.surfaceHover : "transparent"
    border.color: Theme.color.accent
    border.width: dropTarget ? 2 : 0

    FileIcon {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 10
        name: root.icon
        size: 52
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 70
        visible: !root.renaming
        width: Math.min(root.width, label.width + 14)
        height: 22
        radius: 6
        color: root.selected ? Theme.color.accent : root.onDesktop ? Theme.color.surfacePanel : "transparent"

        Label {
            id: label

            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width - 10)
            text: root.name
            elide: Text.ElideMiddle
            color: root.selected ? Theme.color.textOnAccent : Theme.color.textPrimary
            font.pixelSize: Theme.font.small
            font.weight: Font.Medium
        }
    }

    Loader {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 69
        active: root.renaming

        sourceComponent: NameField {
            width: Math.min(implicitWidth, root.width)
            name: root.name
            folder: root.folder
            onAccepted: name => root.renamed(name)
            onCancelled: root.renameCancelled()
        }
    }
}
