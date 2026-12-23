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
    // Seçili tek dosya: arşiv mi, başka bir uygulamayla açılabilir mi
    property bool archive: false
    property bool canOpenWith: false
    // Kenar çubuğundaki belleğin menüsü. diskMounted: çıkarılabilir ve özellikleri var
    property bool disk: false
    property bool diskMounted: false
    property point position
    readonly property bool file: !disk && !trash && selected > 0
    readonly property bool background: !disk && !trash && selected === 0

    signal triggered(action: string)

    function show(position: point) {
        root.position = position;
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

        x: Math.max(8, Math.min(root.position.x, root.width - width - 8))
        y: Math.max(8, Math.min(root.position.y, root.height - height - 8))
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

            // Kenar çubuğundaki bellek
            Action {
                visible: root.disk
                action: "openDisk"
                icon: "open"
                label: qsTr("Aç")
            }

            Action {
                visible: root.disk && root.diskMounted
                action: "ejectDisk"
                icon: "eject"
                label: qsTr("Çıkar")
            }

            MenuSeparator {
                visible: root.disk && root.diskMounted
            }

            // Dosya
            Action {
                visible: root.file && root.archive
                action: "extract"
                icon: "open"
                label: qsTr("Buraya çıkar")
                shortcut: qsTr("Enter")
            }

            Action {
                visible: root.file && !root.archive
                action: "open"
                icon: "open"
                label: qsTr("Aç")
                shortcut: qsTr("Enter")
            }

            Action {
                visible: root.file && root.canOpenWith
                action: "openWith"
                icon: "grid"
                label: qsTr("Birlikte aç…")
            }

            Action {
                visible: root.file
                action: "cut"
                icon: "cut"
                label: qsTr("Kes")
                shortcut: qsTr("Ctrl+X")
            }

            Action {
                visible: root.file
                action: "copy"
                icon: "copy"
                label: qsTr("Kopyala")
                shortcut: qsTr("Ctrl+C")
            }

            Action {
                visible: root.file && !root.archive
                action: "compress"
                icon: "newFolder"
                label: qsTr("Sıkıştır")
            }

            MenuSeparator {
                visible: root.file
            }

            Action {
                visible: root.file && root.selected === 1
                action: "rename"
                icon: "pencil"
                label: qsTr("Yeniden adlandır")
                shortcut: qsTr("F2")
            }

            Action {
                visible: root.file
                action: "trash"
                icon: "trash"
                label: qsTr("Çöp kutusuna taşı")
                shortcut: qsTr("Del")
            }

            MenuSeparator {
                visible: root.file && root.selected === 1
            }

            // Boş yer
            Action {
                visible: root.background
                action: "newFolder"
                icon: "newFolder"
                label: qsTr("Yeni klasör")
                shortcut: qsTr("Ctrl+Shift+N")
            }

            Action {
                visible: root.background
                action: "newTextFile"
                icon: "document"
                label: qsTr("Yeni metin dosyası")
            }

            Action {
                visible: root.background
                enabled: root.canPaste
                action: "paste"
                icon: "paste"
                label: qsTr("Yapıştır")
                shortcut: qsTr("Ctrl+V")
            }

            MenuSeparator {
                visible: root.background
            }

            Action {
                visible: !root.trash && root.selected <= 1 && (!root.disk || root.diskMounted)
                action: "details"
                icon: "info"
                label: qsTr("Özellikler")
                shortcut: qsTr("Alt+Enter")
            }

            // Çöp kutusu
            Action {
                visible: root.trash && !root.disk
                enabled: root.selected > 0
                action: "restore"
                icon: "restart"
                label: qsTr("Geri yükle")
            }

            Action {
                visible: root.trash && !root.disk
                enabled: root.selected > 0
                action: "delete"
                icon: "trash"
                label: qsTr("Kalıcı olarak sil")
                shortcut: qsTr("Del")
            }
        }
    }
}
