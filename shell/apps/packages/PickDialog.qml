// Kurulacak dosyanın seçimi: ev klasöründeki .deb, .rpm, AppImage, .exe ve .msi dosyaları.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.System
import Ankaros.UI
import "Format.js" as Format

ModalDialog {
    id: root

    property var files: []
    property string selected

    signal picked(path: string)

    function show() {
        files = Packages.files();
        selected = files.length > 0 ? files[0].path : "";
        open = true;
    }

    function accept() {
        if (selected.length === 0)
            return;
        open = false;
        picked(selected);
    }

    title: qsTr("Paket seç")
    info: qsTr("Ev klasöründeki ve içindeki klasörlerdeki .deb, .rpm, AppImage, .exe ve .msi dosyaları.")
    Keys.onReturnPressed: root.accept()

    Label {
        visible: root.files.length === 0
        text: qsTr("Kurulabilecek bir dosya bulunamadı")
        color: Theme.color.textSecondary
    }

    ListView {
        id: list

        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(contentHeight, 260)
        visible: root.files.length > 0
        clip: true
        spacing: 2
        boundsBehavior: Flickable.StopAtBounds
        model: root.files

        delegate: Rectangle {
            id: file

            required property var modelData
            readonly property bool current: root.selected === modelData.path

            width: list.width
            height: 54
            radius: Theme.radius.sm
            color: current ? Theme.color.accentSoft : hover.hovered ? Theme.color.surfaceHover : "transparent"

            Column {
                anchors.verticalCenter: parent.verticalCenter
                x: 12
                width: parent.width - 24
                spacing: 3

                Label {
                    width: parent.width
                    text: file.modelData.name
                    color: file.current ? Theme.color.accent : Theme.color.textPrimary
                    font.weight: file.current ? Font.DemiBold : Font.Normal
                    elide: Text.ElideMiddle
                }

                Label {
                    text: Format.join([file.modelData.folder, Format.size(file.modelData.size)])
                    color: Theme.color.textSecondary
                    font.pixelSize: Theme.font.caption
                }
            }

            HoverHandler {
                id: hover
            }

            TapHandler {
                onTapped: root.selected = file.modelData.path
                onDoubleTapped: root.accept()
            }
        }
    }

    RowLayout {
        Layout.alignment: Qt.AlignRight
        spacing: 10

        PushButton {
            primary: false
            text: qsTr("Vazgeç")
            onClicked: root.open = false
        }

        PushButton {
            text: qsTr("Devam")
            enabled: root.selected.length > 0
            onClicked: root.accept()
        }
    }
}
