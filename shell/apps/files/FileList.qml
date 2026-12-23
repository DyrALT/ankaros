// Dosyaların liste görünümü: ad, değiştirilme, tür, boyut. Çöp kutusunda silinme ve eski yeri.
// Başlığa tıklamak o sütuna göre sıralar.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.Files
import Ankaros.UI

Item {
    id: root

    required property FolderModel files
    property string renamingPath

    readonly property int columns: 1
    readonly property int dateWidth: 142
    readonly property int typeWidth: 134
    readonly property int sizeWidth: 80

    signal opened(row: int)
    signal menuRequested(position: point)
    signal fileDragPrepared(icon: string)
    signal fileDragStarted
    signal fileDragEnded
    signal renamed(path: string, name: string)
    signal renameCancelled

    function positionViewAtIndex(index: int, mode: int) {
        list.positionViewAtIndex(index, mode);
    }

    component Heading: Item {
        id: heading

        required property string key
        property string label
        property bool alignRight: false
        readonly property bool current: root.files.sortKey === key

        implicitHeight: 34

        Row {
            anchors.verticalCenter: parent.verticalCenter
            x: heading.alignRight ? parent.width - width : 0
            spacing: 6

            Label {
                text: heading.label
                color: heading.current ? Theme.color.textPrimary : Theme.color.textSecondary
                font.pixelSize: Theme.font.small
                font.weight: heading.current ? Font.DemiBold : Font.Normal
            }

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: heading.current
                name: root.files.descending ? "chevronUp" : "chevronDown"
                size: 12
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: root.files.sortBy(heading.key)
        }
    }

    RowLayout {
        id: headings

        x: 22
        width: parent.width - 44
        height: 38
        spacing: 0

        Heading {
            Layout.fillWidth: true
            key: "name"
            label: qsTr("Ad")
        }

        Heading {
            Layout.preferredWidth: root.dateWidth
            key: "date"
            label: root.files.trash ? qsTr("Silinme") : qsTr("Değiştirilme")
        }

        Heading {
            Layout.preferredWidth: root.typeWidth
            key: "type"
            label: root.files.trash ? qsTr("Eski yeri") : qsTr("Tür")
        }

        Heading {
            Layout.preferredWidth: root.sizeWidth
            key: "size"
            label: qsTr("Boyut")
            alignRight: true
        }
    }

    // Listenin altındaki boş yer
    MouseArea {
        anchors.fill: list
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: mouse => {
            root.forceActiveFocus();
            root.files.clearSelection();
            if (mouse.button === Qt.RightButton)
                root.menuRequested(mapToItem(root, mouse.x, mouse.y));
        }
    }

    ListView {
        id: list

        anchors.fill: parent
        anchors.topMargin: headings.height
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        model: root.files
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: false

        WheelHandler {
            onWheel: event => {
                const delta = event.pixelDelta.y !== 0 ? event.pixelDelta.y : event.angleDelta.y;
                const bottom = Math.max(list.originY, list.originY + list.contentHeight - list.height);
                list.contentY = Math.max(list.originY, Math.min(bottom, list.contentY - delta));
            }
        }

        delegate: Rectangle {
            id: line

            required property int index
            required property string path
            required property string name
            required property string icon
            required property string type
            required property string size
            required property string date
            required property string origin
            required property bool folder
            required property bool selected
            readonly property bool renaming: root.renamingPath === path

            width: list.width
            height: 36
            radius: Theme.radius.sm
            color: selected || drop.containsDrag ? Theme.color.accentSoft
                                                 : mouse.containsMouse ? Theme.color.surfaceHover : "transparent"

            FileMouseArea {
                id: mouse

                anchors.fill: parent
                enabled: !line.renaming
                model: root.files
                row: line.index
                onPressed: root.forceActiveFocus()
                onOpened: root.opened(line.index)
                onMenuRequested: position => root.menuRequested(mapToItem(root, position))
                onDragPrepared: root.fileDragPrepared(line.icon)
                onDragStarted: root.fileDragStarted()
                onDragEnded: root.fileDragEnded()
            }

            DropArea {
                id: drop

                anchors.fill: parent
                enabled: line.folder && !root.files.trash && !line.selected
                keys: ["text/uri-list"]
                onDropped: event => {
                    event.accept(Qt.MoveAction);
                    FileManager.drop(event.urls, line.path);
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 0

                FileIcon {
                    Layout.rightMargin: 10
                    name: line.icon
                    size: 24
                }

                Label {
                    Layout.fillWidth: true
                    Layout.rightMargin: 12
                    visible: !line.renaming
                    text: line.name
                    elide: Text.ElideMiddle
                    font.weight: line.selected ? Font.DemiBold : Font.Normal
                }

                Loader {
                    Layout.fillWidth: true
                    Layout.rightMargin: 12
                    visible: line.renaming
                    active: line.renaming

                    sourceComponent: NameField {
                        name: line.name
                        folder: line.folder
                        onAccepted: name => root.renamed(line.path, name)
                        onCancelled: root.renameCancelled()
                    }
                }

                Repeater {
                    model: [
                        { text: line.date, width: root.dateWidth, right: false },
                        { text: root.files.trash ? line.origin : line.type, width: root.typeWidth, right: false },
                        { text: line.size, width: root.sizeWidth, right: true }
                    ]

                    Label {
                        required property var modelData

                        Layout.preferredWidth: modelData.width
                        Layout.maximumWidth: modelData.width
                        text: modelData.text
                        elide: Text.ElideRight
                        rightPadding: modelData.right ? 0 : 8
                        horizontalAlignment: modelData.right ? Text.AlignRight : Text.AlignLeft
                        color: Theme.color.textSecondary
                        font.pixelSize: Theme.font.small
                    }
                }
            }
        }
    }
}
