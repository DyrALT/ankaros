// Kenar çubuğu: sık kullanılan klasörler, konumlar ve çöp kutusu. Üstlerine dosya bırakılabilir.
pragma ComponentBehavior: Bound

import QtQuick

import Ankaros.Files
import Ankaros.UI

Rectangle {
    id: root

    property string path
    // USB bellekler: Disks.volumes
    property var volumes: []

    signal opened(path: string)
    signal diskOpened(volume: var)
    signal diskEjected(volume: var)
    signal diskMenuRequested(volume: var, position: point)

    color: Theme.color.surfaceSidebar

    component Place: Rectangle {
        id: place

        required property string label
        required property string icon
        required property string path
        // Bellekse Disks'teki bilgisi
        property var volume: null
        readonly property bool ejectable: volume?.state === "mounted"
        readonly property bool current: path.length > 0
                                        && (root.path === path || (volume !== null && root.path.startsWith(path + "/")))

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
                width: place.width - 46 - (place.volume ? 28 : 0)
                text: place.label
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: place.current ? Theme.color.accent : Theme.color.textPrimary
                font.weight: place.current ? Font.DemiBold : Font.Normal
            }
        }

        MouseArea {
            id: mouse

            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: place.volume ? Qt.LeftButton | Qt.RightButton : Qt.LeftButton
            onClicked: event => {
                if (event.button === Qt.RightButton)
                    root.diskMenuRequested(place.volume, mapToItem(root, event.x, event.y));
                else if (place.volume)
                    root.diskOpened(place.volume);
                else
                    root.opened(place.path);
            }
        }

        HoverButton {
            anchors.right: parent.right
            anchors.rightMargin: 4
            anchors.verticalCenter: parent.verticalCenter
            width: 26
            height: 26
            radius: 13
            visible: place.ejectable
            onClicked: root.diskEjected(place.volume)

            Icon {
                anchors.centerIn: parent
                name: "eject"
                size: 14
            }
        }

        DropArea {
            id: drop

            anchors.fill: parent
            enabled: place.path.length > 0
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

            Repeater {
                model: root.volumes.filter(volume => volume.state !== "ejected" || volume.path.length === 0)

                Place {
                    required property var modelData

                    label: modelData.name
                    icon: "usb"
                    path: modelData.path
                    volume: modelData
                }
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
