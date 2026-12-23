// Sinyal gücünü gösteren Wi-Fi simgesi: eksik dalgalar soluk çizilir. bars 0-3, 0 ise hepsi soluk.
import QtQuick

Item {
    id: root

    property int bars: 3
    property color color: Theme.color.textPrimary
    property real size: 18

    implicitWidth: size
    implicitHeight: size

    Icon {
        visible: root.bars < 3
        name: "wifi"
        size: root.size
        color: root.color
        opacity: 0.25
    }

    Icon {
        visible: root.bars > 0
        name: root.bars >= 3 ? "wifi" : "wifi" + root.bars
        size: root.size
        color: root.color
    }
}
