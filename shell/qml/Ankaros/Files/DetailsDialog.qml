// Bir dosyanın özellikleri: tür, boyut, konum, tarih. Klasörün boyutu sayılınca gelir.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.UI

ModalDialog {
    id: root

    property var file: ({})
    property string size

    function show(path: string) {
        file = FileManager.details(path);
        size = file.size;
        if (file.folder) {
            size = qsTr("Hesaplanıyor…");
            FileManager.measure(path);
        }
        open = true;
    }

    Keys.onReturnPressed: open = false

    Connections {
        target: FileManager

        function onMeasured(path: string, size: string) {
            if (path === root.file.path)
                root.size = size;
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 14

        FileIcon {
            name: root.file.icon ?? ""
            size: 48
        }

        Label {
            Layout.fillWidth: true
            text: root.file.name ?? ""
            font.pixelSize: 17
            font.weight: Font.Bold
            wrapMode: Text.WrapAnywhere
            maximumLineCount: 3
            elide: Text.ElideRight
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 20
        rowSpacing: 10

        Repeater {
            model: [
                qsTr("Tür"), root.file.type ?? "",
                qsTr("Boyut"), root.size,
                qsTr("Konum"), root.file.location ?? "",
                qsTr("Değiştirilme"), root.file.date ?? ""
            ]

            Label {
                required property string modelData
                required property int index

                Layout.fillWidth: index % 2 === 1
                text: modelData
                color: index % 2 === 0 ? Theme.color.textSecondary : Theme.color.textPrimary
                elide: Text.ElideMiddle
            }
        }
    }

    PushButton {
        Layout.alignment: Qt.AlignRight
        text: qsTr("Kapat")
        onClicked: root.open = false
    }
}
