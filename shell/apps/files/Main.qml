// Dosyalar'ın penceresi. Pencere çerçevesini ankaros'ta compositor çizer (karar 0007).
import QtCore
import QtQml
import QtQuick

import Ankaros.Files
import Ankaros.System
import Ankaros.UI

Window {
    id: window

    // Açılacak klasör ya da seçilecek dosya
    property string path
    property bool trash: false
    // Doluysa kayıtlı görünümün yerine: grid, list
    property string view
    // Ekran görüntüleri için: menu, details, conflict
    property string show
    property string screenshot

    width: 960
    height: 574
    minimumWidth: 640
    minimumHeight: 400
    visible: true
    title: qsTr("Dosyalar")
    color: Theme.color.surfaceWindow

    Settings {
        id: settings

        property string view: "grid"
    }

    // "Birlikte aç" penceresindeki uygulamaların simgeleri
    Binding {
        target: AppImages
        property: "map"
        value: Object.assign({}, StoreCatalog.icons, AppCatalog.icons)
    }

    FilesPanel {
        id: panel

        anchors.fill: parent
        focus: true
        view: window.view.length > 0 ? window.view : settings.view
        onViewRequested: view => {
            window.view = "";
            settings.view = view;
        }
        Component.onCompleted: {
            if (window.trash)
                navigate(FileManager.trashPath);
            else if (window.path.length === 0 || !FileManager.exists(window.path))
                navigate(FileManager.home);
            else if (FileManager.isFolder(window.path))
                navigate(window.path);
            else
                reveal(window.path);
            if (window.show.length > 0)
                preview(window.show);
        }
    }

    Timer {
        running: window.screenshot.length > 0
        interval: 800
        onTriggered: panel.grabToImage(result => {
            result.saveToFile(window.screenshot);
            Qt.quit();
        })
    }
}
