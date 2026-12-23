// Pencerenin içindeki iletişim penceresi: arkası kararır, Esc ile kapanır.
import QtQuick
import QtQuick.Layouts

Item {
    id: root

    property bool open: false
    property string title
    property string info
    default property alias content: body.data

    anchors.fill: parent
    visible: open
    focus: open
    onOpenChanged: if (open) forceActiveFocus()
    Keys.onEscapePressed: root.open = false
    // Alanların işlemediği tuşlar arkadaki sayfaya geçmesin. Enter, alan onu kullandıktan sonra da buraya gelir.
    Keys.onPressed: event => event.accepted = true

    Rectangle {
        anchors.fill: parent
        color: Theme.color.scrim

        // Arkadaki sayfa tıklanmasın ve kaydırılmasın
        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            onWheel: wheel => wheel.accepted = true
        }
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(440, parent.width - 48)
        height: body.implicitHeight + 48
        radius: 16
        color: Theme.color.surfaceWindow
        border.color: Theme.color.border

        MouseArea {
            anchors.fill: parent
        }

        ColumnLayout {
            id: body

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 24
            spacing: Theme.spacing.lg

            SettingLabel {
                visible: root.title.length > 0
                text: root.title
                info: root.info
                font.pixelSize: 17
                font.weight: Font.Bold
            }
        }
    }
}
