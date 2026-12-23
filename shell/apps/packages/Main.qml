// Paket Merkezi'nin penceresi. Pencere çerçevesini ankaros'ta compositor çizer (karar 0007).
import QtQuick
import QtQml

import Ankaros.System
import Ankaros.UI

Window {
    id: window

    // Açılış sayfası: discover, apps, layers
    property string page: "discover"
    property string dialog
    // Önizleme için: Keşfet'te aranacak metin ve sayfası açılacak uygulama
    property string search
    property string app
    // Onayı açılacak uygulama (Dosyalar'da açacak uygulaması olmayan dosyalar için)
    property string install
    // Açılınca kurulacak dosya (Dosyalar uygulamasından)
    property string file
    // Boş değilse açılıştan kısa süre sonra pencerenin görüntüsü bu dosyaya kaydedilir ve uygulama kapanır
    property string screenshot

    width: 900
    height: 600
    minimumWidth: 720
    minimumHeight: 480
    visible: true
    title: qsTr("Paket Merkezi")
    color: Theme.color.surfaceWindow

    // Kurulan uygulamaların kendi resimleri
    Binding {
        target: AppImages
        property: "map"
        value: Object.assign({}, StoreCatalog.icons, AppCatalog.icons)
    }

    PackagesPanel {
        id: panel

        anchors.fill: parent
        page: window.page
        Component.onCompleted: {
            panel.openDialog(window.dialog);
            panel.openStore(window.app, window.search);
            if (window.install.length > 0)
                panel.installApp(window.install);
            if (window.file.length > 0)
                panel.openFile(window.file);
        }
    }

    Timer {
        running: window.screenshot.length > 0
        interval: 1200
        onTriggered: panel.grabToImage(result => {
            result.saveToFile(window.screenshot);
            Qt.quit();
        })
    }
}
