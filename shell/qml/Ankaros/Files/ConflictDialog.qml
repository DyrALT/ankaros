// Aynı adlı dosya sorusu: Atla, İkisini de tut, Değiştir. FileManager.conflict doluyken açıktır.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.UI

ModalDialog {
    id: root

    readonly property var conflict: FileManager.conflict
    readonly property bool asked: conflict.name !== undefined

    title: asked ? qsTr("“%1” burada zaten var").arg(conflict.name) : ""
    info: qsTr("Değiştirirsen eskisi çöp kutusuna gider. Esc bütün işlemden vazgeçer.")
    onAskedChanged: open = asked
    Component.onCompleted: open = asked
    onOpenChanged: if (!open && asked) FileManager.resolveConflict("cancel")

    Repeater {
        model: root.asked ? [
            { title: qsTr("Buradaki"), file: root.conflict.existing },
            { title: qsTr("Gelen"), file: root.conflict.incoming }
        ] : []

        Rectangle {
            id: card

            required property var modelData

            Layout.fillWidth: true
            implicitHeight: 60
            radius: 14
            color: Theme.color.surfaceHover

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 14

                FileIcon {
                    name: card.modelData.file.icon
                    size: 36
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        Layout.fillWidth: true
                        text: card.modelData.title
                        font.weight: Font.DemiBold
                    }

                    Label {
                        Layout.fillWidth: true
                        text: [card.modelData.file.date, card.modelData.file.size].filter(part => part).join(" · ")
                        color: Theme.color.textSecondary
                        font.pixelSize: Theme.font.small
                    }
                }
            }
        }
    }

    RowLayout {
        Layout.alignment: Qt.AlignRight
        spacing: 10

        PushButton {
            primary: false
            text: qsTr("Atla")
            onClicked: FileManager.resolveConflict("skip")
        }

        PushButton {
            primary: false
            text: qsTr("İkisini de tut")
            onClicked: FileManager.resolveConflict("both")
        }

        PushButton {
            text: qsTr("Değiştir")
            onClicked: FileManager.resolveConflict("replace")
        }
    }
}
