// Süzgeç düğmesi (Figma: Kategori). Seçili olan vurgu renginde.
import QtQuick

Rectangle {
    id: root

    property alias text: label.text
    property bool selected: false

    signal clicked

    implicitWidth: label.implicitWidth + 28
    implicitHeight: 30
    radius: 15
    color: selected ? Theme.color.accentSoft
                    : mouse.containsMouse ? Theme.color.surfacePressed : Theme.color.surfaceHover

    Label {
        id: label

        anchors.centerIn: parent
        color: root.selected ? Theme.color.accent : Theme.color.textPrimary
        font.pixelSize: Theme.font.small
        font.weight: root.selected ? Font.DemiBold : Font.Normal
    }

    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        onClicked: root.clicked()
    }
}
