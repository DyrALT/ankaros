// Alt çubuktaki uygulama: simge ve altında çalışma göstergesi.
// Gösterge: çalışmıyorsa yok, çalışıyorsa kısa, etkin pencereyse uzun. Açılırken simge soluktur, altında
// kayan bir çizgi ve üstünde "… açılıyor…" balonu görünür.
import QtQuick

import Ankaros.UI

HoverButton {
    id: root

    property string app
    property bool running: false
    property bool active: false
    property bool opening: false
    // Balon görünebilir mi: aynı anda yalnızca son başlatılan uygulamanınki görünür
    property bool bubbleShown: false

    implicitWidth: Theme.size.taskIcon + 2 * Theme.spacing.xs
    implicitHeight: Theme.size.taskIcon + 11
    radius: 10
    checked: active

    AppIcon {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 5
        app: root.app
        size: Theme.size.taskIcon
        opacity: root.opening ? 0.5 : 1

        Behavior on opacity {
            NumberAnimation { duration: Theme.motion.normal }
        }
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 2
        width: 24
        height: 3
        radius: 1.5
        color: Theme.color.accentSoft
        visible: root.opening

        // Kareler yavaş çiziliyorsa (GPU yok) çizgi ortada durur: kaydırmak açılan uygulamanın işlemcisini
        // yer, QEMU'da Dosyalar'ın açılışı yaklaşık 3 saniye uzuyordu
        Rectangle {
            id: slider

            property bool slowFrames: false

            width: 10
            height: 3
            radius: 1.5
            color: Theme.color.accent

            FrameAnimation {
                running: root.opening && !slider.slowFrames
                onTriggered: {
                    if (currentFrame > 3 && smoothFrameTime > 0.05) {
                        slider.slowFrames = true;
                        slider.x = 7;
                    } else {
                        slider.x = 7 - 7 * Math.cos(elapsedTime * Math.PI / 0.7);
                    }
                }
            }
        }
    }

    // Hemen açılan uygulamada balon yanıp sönmesin
    Timer {
        id: bubbleDelay

        interval: 400
        running: root.opening
    }

    Bubble {
        // mapToItem yer değişince kendiliğinden yenilenmez: yeni eklenen öğe önce soldadır, x'i okumak
        // satıra yerleşince yeniden hesaplatır
        readonly property point position: root.opening && parent && root.x >= 0
            ? root.mapToItem(parent, (root.width - width) / 2, -height - 12) : Qt.point(0, 0)

        parent: root.Window.contentItem
        x: position.x
        y: position.y
        shown: root.opening && root.bubbleShown && !bubbleDelay.running
        text: qsTr("%1 açılıyor…").arg(root.app)
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 2
        width: root.active ? 16 : 6
        height: 3
        radius: 1.5
        color: Theme.color.accent
        visible: root.running && !root.opening

        Behavior on width {
            NumberAnimation { duration: Theme.motion.normal; easing.type: Theme.motion.easing }
        }
    }
}
