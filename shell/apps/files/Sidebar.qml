// Kenar çubuğu: sık kullanılan klasörler, konumlar ve çöp kutusu. Üstlerine dosya bırakılabilir.
pragma ComponentBehavior: Bound

import QtQuick

import Ankaros.Files
import Ankaros.UI

Rectangle {
    id: root

    property string path

    signal opened(path: string)

    color: Theme.color.surfaceSidebar

    component Place: Rectangle {
        id: place

        required property string label
        required property string icon
        required property string path
        readonly property bool current: root.path === path

        width: parent?.width ?? 0
        height: 34
        radius: Theme.radius.sm
        color: current || drop.containsDrag ? Theme.color.accentSoft
                                            : mouse.containsMouse ? Theme.color.surfaceHover : "transparent"

        Row {
            anchors.verticalCenter: parent.verticalCenter
            x: 10
            spacing: 10

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: place.icon
                size: 16
                color: place.current ? Theme.color.accent : Theme.color.textPrimary
            }

            Label {
                text: place.label
                color: place.current ? Theme.color.accent : Theme.color.textPrimary
                font.weight: place.current ? Font.DemiBold : Font.Normal
            }
        }

        MouseArea {
            id: mouse

            anchors.fill: parent
            hoverEnabled: true
            onClicked: root.opened(place.path)
        }

        DropArea {
            id: drop

            anchors.fill: parent
            keys: ["text/uri-list"]
            onDropped: event => {
                event.accept(Qt.MoveAction);
                FileManager.drop(event.urls, place.path);
            }
        }
    }

    component Heading: Label {
        height: 26
        leftPadding: 10
        verticalAlignment: Text.AlignVCenter
        color: Theme.color.textSecondary
        font.pixelSize: Theme.font.caption
        font.weight: Font.DemiBold
    }

    Flickable {
        anchors.fill: parent
        anchors.margins: 10
        contentHeight: column.height
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        Column {
            id: column

            width: parent.width

            Heading {
                text: qsTr("Sık kullanılanlar")
            }

            Repeater {
                model: FileManager.places

                Place {
                    required property var modelData

                    label: modelData.label
                    icon: modelData.icon
                    path: modelData.path
                }
            }

            Heading {
                text: qsTr("Konumlar")
            }

            Place {
                label: qsTr("Bilgisayar")
                icon: "disk"
                path: "/"
            }

            Item {
                width: 1
                height: 8
            }

            Place {
                label: qsTr("Çöp kutusu")
                icon: "trash"
                path: FileManager.trashPath
            }
        }
    }
}
