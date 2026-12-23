// Sürüklenen dosyaların imlecin yanındaki resmi: üst üste iki simge ve sayı. Dosyalar text/uri-list
// olarak sürüklenir, başka uygulamalara da bırakılabilir.
import QtQuick

import Ankaros.UI

Item {
    id: root

    property var paths: []
    property string icon
    property url image
    // Sürükleme istendi, resim bekleniyor
    property bool waiting: false

    // Yalnızca gösterilecekse (masaüstü): resmi alınmaz
    function setFiles(paths: list<string>, icon: string) {
        root.paths = paths;
        root.icon = icon;
    }

    // Basılınca çağrılır: resim bir sonraki karede hazır olur
    function prepare(paths: list<string>, icon: string) {
        setFiles(paths, icon);
        root.image = "";
        waiting = false;
        grabToImage(result => {
            root.image = result.url;
            if (root.waiting)
                Qt.callLater(() => {
                    if (root.waiting)
                        root.start();
                });
        });
    }

    // Resim daha hazır değilse hazır olunca başlar: sonradan değiştirilemiyor
    function start() {
        waiting = image.toString().length === 0;
        // Automatic türünde sürüklemeyi başlatan budur, bırakılınca kendiliğinden false olur
        if (!waiting)
            Drag.active = true;
    }

    // Resim hazır olmadan bırakıldı
    function cancel() {
        waiting = false;
    }

    width: 72
    height: 68
    // Üstteki öğenin zemininin altında çizilir: ekranda görünmez ama resmi alınabilir
    z: -1
    Drag.dragType: Drag.Automatic
    Drag.supportedActions: Qt.MoveAction | Qt.CopyAction
    Drag.proposedAction: Qt.MoveAction
    Drag.mimeData: ({ "text/uri-list": FileManager.uriList(root.paths) })
    Drag.imageSource: root.image
    Drag.hotSpot: Qt.point(20, 24)

    FileIcon {
        x: 12
        visible: root.paths.length > 1
        opacity: 0.6
        name: root.icon
        size: 52
    }

    FileIcon {
        y: 8
        opacity: 0.9
        name: root.icon
        size: 52
    }

    Rectangle {
        x: 44
        y: 44
        visible: root.paths.length > 1
        width: Math.max(22, badge.implicitWidth + 12)
        height: 22
        radius: 11
        color: Theme.color.accent

        Label {
            id: badge

            anchors.centerIn: parent
            text: root.paths.length
            color: Theme.color.textOnAccent
            font.pixelSize: Theme.font.small
            font.weight: Font.Bold
        }
    }
}
