// Sağ tık menüsü. Dosyanın üstünde, boş yerde ve çöp kutusunda farklı satırlar gösterir.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.UI

Item {
    id: root

    property bool open: false
    property int selected: 0
    property bool trash: false
    property bool canPaste: false

    signal triggered(action: string)

    function show(position: point) {
        panel.x = Math.max(8, Math.min(position.x, width - panel.width - 8));
        panel.y = Math.max(8, Math.min(position.y, height - panel.height - 8));
        open = true;
    }

    anchors.fill: parent
    visible: open

    component Action: MenuItem {
        required property string action

        onClicked: {
            root.open = false;
            root.triggered(action);
        }
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onPressed: root.open = false
        onWheel: wheel => wheel.accepted = true
    }

    GlassPanel {
        id: panel

        width: 240
        height: column.implicitHeight + 12
        radius: Theme.radius.md
        tint: Theme.color.surfaceWindow

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
        }

        ColumnLayout {
            id: column

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 6
            spacing: 2

            // Dosya
            Action {
                visible: !root.trash && root.selected > 0
                action: "open"
                icon: "open"
                label: qsTr("Aç")
                shortcut: qsTr("Enter")
            }

            Action {
                visible: !root.trash && root.selected > 0
                action: "cut"
                icon: "cut"
                label: qsTr("Kes")
                shortcut: qsTr("Ctrl+X")
            }

            Action {
                visible: !root.trash && root.selected > 0
                action: "copy"
                icon: "copy"
                label: qsTr("Kopyala")
                shortcut: qsTr("Ctrl+C")
            }

            MenuSeparator {
                visible: !root.trash && root.selected > 0
            }

            Action {
                visible: !root.trash && root.selected === 1
                action: "rename"
                icon: "pencil"
                label: qsTr("Yeniden adlandır")
                shortcut: qsTr("F2")
            }

            Action {
                visible: !root.trash && root.selected > 0
                action: "trash"
                icon: "trash"
                label: qsTr("Çöp kutusuna taşı")
                shortcut: qsTr("Del")
            }

            MenuSeparator {
                visible: !root.trash && root.selected === 1
            }

            // Boş yer
            Action {
                visible: !root.trash && root.selected === 0
                action: "newFolder"
                icon: "newFolder"
                label: qsTr("Yeni klasör")
                shortcut: qsTr("Ctrl+Shift+N")
            }

            Action {
                visible: !root.trash && root.selected === 0
                action: "newTextFile"
                icon: "document"
                label: qsTr("Yeni metin dosyası")
            }

            Action {
                visible: !root.trash && root.selected === 0
                enabled: root.canPaste
                action: "paste"
                icon: "paste"
                label: qsTr("Yapıştır")
                shortcut: qsTr("Ctrl+V")
            }

            MenuSeparator {
                visible: !root.trash && root.selected === 0
            }

            Action {
                visible: !root.trash && root.selected <= 1
                action: "details"
                icon: "info"
                label: qsTr("Özellikler")
                shortcut: qsTr("Alt+Enter")
            }

            // Çöp kutusu
            Action {
                visible: root.trash
                enabled: root.selected > 0
                action: "restore"
                icon: "restart"
                label: qsTr("Geri yükle")
            }

            Action {
                visible: root.trash
                enabled: root.selected > 0
                action: "delete"
                icon: "trash"
                label: qsTr("Kalıcı olarak sil")
                shortcut: qsTr("Del")
            }
        }
    }
}
