// Alt çubuğun üstünde, sağda çıkan bildirim kartı: solda simge (çocuk öğe), başlık, ayrıntı, isteğe bağlı
// düğme ve kapatma düğmesi. Fare üstünde değilse bir süre sonra kendiliğinden kapanır.
import QtQuick
import QtQuick.Layouts

import Ankaros.UI

Rectangle {
    id: root

    default property alias icon: iconSlot.data
    required property string title
    required property string detail
    // Düğmenin yazısı, boşsa düğme yok
    property string action
    property bool primaryAction: false
    property bool expires: true

    signal actionClicked
    signal dismissed

    implicitWidth: 360
    implicitHeight: Math.max(64, text.implicitHeight + 24)
    radius: 14
    color: Theme.color.surfaceWindow
    border.color: Theme.color.border

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
    }

    Timer {
        running: root.expires && !hover.hovered
        interval: 8000
        onTriggered: root.dismissed()
    }

    HoverHandler {
        id: hover
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 10
        spacing: 14

        Item {
            id: iconSlot

            implicitWidth: childrenRect.width
            implicitHeight: childrenRect.height
        }

        ColumnLayout {
            id: text

            Layout.fillWidth: true
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: root.title
                textFormat: Text.PlainText
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }

            Label {
                Layout.fillWidth: true
                visible: root.detail.length > 0
                text: root.detail
                color: Theme.color.textSecondary
                font.pixelSize: Theme.font.small
                wrapMode: Text.Wrap
            }
        }

        PushButton {
            visible: root.action.length > 0
            primary: root.primaryAction
            text: root.action
            onClicked: root.actionClicked()
        }

        HoverButton {
            implicitWidth: 28
            implicitHeight: 28
            radius: 14
            onClicked: root.dismissed()

            Icon {
                anchors.centerIn: parent
                name: "close"
                size: 14
            }
        }
    }
}
