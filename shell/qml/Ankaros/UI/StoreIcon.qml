// Mağazadaki uygulamanın simgesi (Figma: Uygulama simgesi). Debian deposundaki paketlerin simgesi
// kurulmadan bilinmez, baş harfleri gösterilir.
import QtQuick

Item {
    id: root

    property var entry: ({})
    property real size: 48

    implicitWidth: size
    implicitHeight: size

    AppIcon {
        visible: !root.entry.repo
        size: root.size
        app: root.entry.name ?? ""
    }

    Rectangle {
        anchors.fill: parent
        visible: root.entry.repo ?? false
        radius: root.size * 0.24
        color: "#756b5e"

        Label {
            anchors.centerIn: parent
            text: (root.entry.name ?? "").charAt(0)
            color: "#ffffff"
            font.pixelSize: root.size * 0.42
            font.weight: Font.Bold
        }
    }
}
