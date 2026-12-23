// Araç çubuğu: geri, ileri, klasörün yolu, görünüm, yeni klasör ve arama. Çöp kutusunda görünüm ve yeni
// klasör yerine Geri yükle ve Çöpü boşalt.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.Files
import Ankaros.UI

Item {
    id: root

    required property FolderModel model
    property bool canGoBack: false
    property bool canGoForward: false
    property string view

    signal backClicked
    signal forwardClicked
    signal opened(path: string)
    signal viewRequested(view: string)
    signal newFolderClicked
    signal restoreClicked
    signal emptyTrashClicked
    // Aramadan listeye dönüldü (Esc, Enter, aşağı ok)
    signal searchLeft

    function focusSearch() {
        search.focusInput();
    }

    implicitHeight: 48

    component ToolButton: HoverButton {
        id: button

        property string icon
        property bool active: false

        implicitWidth: 32
        implicitHeight: 32
        radius: Theme.radius.sm
        opacity: enabled ? 1 : 0.35

        Icon {
            anchors.centerIn: parent
            name: button.icon
            size: 16
            color: button.active ? Theme.color.accent : Theme.color.textPrimary
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 16
        spacing: 10

        Row {
            ToolButton {
                icon: "chevronLeft"
                enabled: root.canGoBack
                onClicked: root.backClicked()
            }

            ToolButton {
                icon: "chevronRight"
                enabled: root.canGoForward
                onClicked: root.forwardClicked()
            }
        }

        // Yolun son parçaları. Sığmayan baştaki parçalar "…" olur.
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: {
                    const parts = FileManager.breadcrumbs(root.model.path);
                    if (parts.length <= 3)
                        return parts;
                    return [{ label: "…", path: parts[parts.length - 4].path }].concat(parts.slice(-3));
                }

                RowLayout {
                    id: part

                    required property var modelData
                    required property int index
                    readonly property bool last: root.model.path === modelData.path

                    Layout.maximumWidth: implicitWidth
                    Layout.fillWidth: true
                    spacing: 6

                    Icon {
                        visible: part.index > 0
                        name: "chevronRight"
                        size: 12
                        color: Theme.color.textSecondary
                    }

                    Label {
                        Layout.fillWidth: true
                        text: part.modelData.label
                        elide: Text.ElideMiddle
                        color: part.last || link.containsMouse ? Theme.color.textPrimary : Theme.color.textSecondary
                        font.pixelSize: Theme.font.large
                        font.weight: part.last ? Font.DemiBold : Font.Normal

                        MouseArea {
                            id: link

                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: root.opened(part.modelData.path)
                        }
                    }
                }
            }

            Item {
                Layout.fillWidth: true
            }
        }

        Rectangle {
            visible: !root.model.trash
            implicitWidth: 68
            implicitHeight: 32
            radius: 10
            color: Theme.color.surfaceHover

            Row {
                anchors.centerIn: parent

                Repeater {
                    model: [{ view: "grid", icon: "grid" }, { view: "list", icon: "list" }]

                    Rectangle {
                        id: segment

                        required property var modelData
                        readonly property bool current: root.view === modelData.view

                        width: 32
                        height: 28
                        radius: Theme.radius.sm
                        color: current ? Theme.color.surfaceWindow : "transparent"

                        Icon {
                            anchors.centerIn: parent
                            name: segment.modelData.icon
                            size: 15
                            color: segment.current ? Theme.color.accent : Theme.color.textPrimary
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.viewRequested(segment.modelData.view)
                        }
                    }
                }
            }
        }

        ToolButton {
            visible: !root.model.trash
            icon: "newFolder"
            onClicked: root.newFolderClicked()
        }

        PushButton {
            visible: root.model.trash
            primary: false
            enabled: root.model.selectedCount > 0
            text: qsTr("Geri yükle")
            onClicked: root.restoreClicked()
        }

        PushButton {
            visible: root.model.trash
            enabled: root.model.count > 0
            text: qsTr("Çöpü boşalt")
            onClicked: root.emptyTrashClicked()
        }

        InputField {
            id: search

            implicitWidth: 160
            implicitHeight: 32
            placeholder: qsTr("Ara")
            onTextChanged: searchDelay.restart()
            onAccepted: root.searchLeft()
            Keys.onEscapePressed: {
                clear();
                root.searchLeft();
            }
            Keys.onDownPressed: root.searchLeft()

            // Her harfte klasörü baştan dolaşmasın
            Timer {
                id: searchDelay

                interval: 250
                onTriggered: root.model.query = search.text.trim()
            }

            Connections {
                target: root.model

                // Başka klasöre geçince arama biter
                function onPathChanged() {
                    search.clear();
                    searchDelay.stop();
                }
            }
        }
    }
}
