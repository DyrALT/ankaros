// Pencerenin içeriği (Figma: "Faz 5 · Dosyalar"): kenar çubuğu, araç çubuğu, dosyalar, durum çubuğu,
// menü ve iletişim pencereleri. Klavye kısayolları da burada.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.Files
import Ankaros.System
import Ankaros.UI

FocusScope {
    id: root

    property string view: "grid"
    property string renamingPath
    // Gezilen klasörler ve şu ankinin sırası
    property var history: []
    property int position: -1
    // Hızlı yazılan harfler (listede o adla başlayanı bulmak için)
    property string typed
    readonly property Item fileView: loader.item as Item

    signal viewRequested(view: string)

    function navigate(path: string) {
        if (path === folder.path)
            return;
        history = history.slice(0, position + 1).concat([path]);
        position = history.length - 1;
        show(path);
    }

    function show(path: string) {
        renamingPath = "";
        folder.path = path;
        focusFiles();
    }

    function go(step: int) {
        const next = position + step;
        if (next < 0 || next >= history.length)
            return;
        const from = folder.path;
        position = next;
        show(history[next]);
        // Geri dönünce az önceki klasör seçili gelir
        if (step < 0 && FileManager.parentFolder(from) === folder.path)
            folder.selectPaths([from]);
    }

    function goUp() {
        const from = folder.path;
        if (from === "/" || folder.trash || FileManager.isDiskRoot(from))
            return;
        navigate(FileManager.parentFolder(from));
        folder.selectPaths([from]);
    }

    function reveal(path: string) {
        navigate(FileManager.parentFolder(path));
        folder.selectPaths([path]);
    }

    function focusFiles() {
        fileView?.forceActiveFocus();
    }

    function openRow(row: int) {
        if (folder.trash)
            return;
        if (folder.isFolder(row))
            navigate(folder.pathAt(row));
        else
            FileManager.start(FileManager.openCommand(folder.pathAt(row)));
    }

    function openSelected() {
        const paths = folder.selectedPaths();
        if (paths.length === 1) {
            openRow(folder.indexOf(paths[0]));
            return;
        }
        for (const path of paths) {
            if (!FileManager.isFolder(path))
                FileManager.start(FileManager.openCommand(path));
        }
    }

    function create(path: string) {
        if (path.length === 0)
            return;
        folder.query = "";
        folder.selectPaths([path]);
        renamingPath = path;
    }

    function rename(path: string, name: string) {
        const renamed = FileManager.rename(path, name);
        renamingPath = "";
        folder.selectPaths([renamed.length > 0 ? renamed : path]);
        focusFiles();
    }

    function askDelete(paths: list<string>) {
        messageDialog.ask(qsTr("%1 öğe kalıcı olarak silinsin mi?").arg(paths.length), qsTr("Bu geri alınamaz."),
                          qsTr("Sil"), () => FileManager.deleteForever(paths));
    }

    function trigger(action: string) {
        const paths = folder.selectedPaths();
        if (menu.disk && action === "openDisk") {
            openDisk(menu.volume);
        } else if (menu.disk && action === "ejectDisk") {
            Disks.eject(menu.volume.id);
        } else if (menu.disk && action === "details") {
            detailsDialog.show(menu.volume.path);
        } else if (action === "open") {
            openSelected();
        } else if (action === "openWith") {
            if (paths.length === 1)
                openDialogs.openWith(paths[0]);
        } else if (action === "extract") {
            if (paths.length === 1)
                FileManager.extract(paths[0]);
        } else if (action === "compress") {
            if (paths.length > 0)
                FileManager.compress(paths);
        } else if (action === "cut" || action === "copy") {
            if (!folder.trash)
                FileManager.copyToClipboard(paths, action === "cut");
        } else if (action === "paste") {
            if (!folder.trash)
                FileManager.paste(folder.path);
        } else if (action === "rename") {
            if (!folder.trash && paths.length === 1)
                renamingPath = paths[0];
        } else if (action === "trash" || action === "delete") {
            if (paths.length === 0)
                return;
            if (folder.trash)
                askDelete(paths);
            else
                FileManager.moveToTrash(paths);
        } else if (action === "restore") {
            FileManager.restore(paths);
        } else if (action === "newFolder") {
            if (!folder.trash)
                create(FileManager.newFolder(folder.path));
        } else if (action === "newTextFile") {
            create(FileManager.newTextFile(folder.path));
        } else if (action === "details") {
            detailsDialog.show(paths[0] ?? folder.path);
        }
    }

    function move(step: int, extend: bool) {
        if (folder.count === 0)
            return;
        // Shift ile seçimin başı sabit kalır, ucu yürür
        const from = extend && cursor >= 0 ? cursor : folder.currentIndex;
        const row = from < 0 ? 0 : Math.max(0, Math.min(folder.count - 1, from + step));
        if (extend)
            folder.selectTo(row);
        else
            folder.select(row);
        cursor = row;
        showRow(row);
    }

    property int cursor: -1

    function showRow(row: int) {
        if (row < 0)
            return;
        if (fileView instanceof FileGrid)
            (fileView as FileGrid).positionViewAtIndex(row, GridView.Contain);
        else if (fileView instanceof FileList)
            (fileView as FileList).positionViewAtIndex(row, ListView.Contain);
    }

    // Bağlı değilse önce bağlanır, sonucu onMountFinished'te açılır
    property string pendingDisk

    function openDisk(volume: var) {
        if (volume.path.length > 0) {
            navigate(volume.path);
        } else {
            pendingDisk = volume.id;
            Disks.mount(volume.id);
        }
    }

    function openDiskMenu(volume: var, position: point) {
        menu.volume = volume;
        menu.disk = true;
        menu.diskMounted = volume.state === "mounted";
        menu.show(position);
    }

    function openMenu(position: point) {
        const paths = folder.selectedPaths();
        menu.disk = false;
        menu.archive = paths.length === 1 && FileManager.isArchive(paths[0]);
        menu.canOpenWith = paths.length === 1 && FileManager.canOpenWith(paths[0]);
        menu.canPaste = FileManager.clipboardHasFiles();
        menu.show(position);
    }

    // Ekran görüntüleri için (--show)
    function preview(name: string) {
        folder.select(0);
        if (name === "menu")
            openMenu(Qt.point(400, 60));
        else if (name === "details")
            detailsDialog.show(folder.pathAt(0));
        else if (name === "conflict")
            FileManager.transfer([folder.pathAt(folder.count - 1)], folder.pathAt(0), false);
        else if (name === "rename")
            renamingPath = folder.pathAt(0);
        else if (name === "openwith")
            openDialogs.choose(folder.path + "/Kira sözleşmesi.pdf",
                               [{ id: "papers", name: "Papers" }, { id: "firefox", name: "Firefox" }]);
        else if (name === "missing")
            openDialogs.showMissing(folder.path + "/Kira sözleşmesi.pdf");
        else if (name === "password")
            openDialogs.askPassword(folder.path + "/yedek.zip", true);
    }

    Keys.onPressed: event => {
        const control = event.modifiers & Qt.ControlModifier;
        const shift = event.modifiers & Qt.ShiftModifier;
        const alt = event.modifiers & Qt.AltModifier;
        const columns = fileView instanceof FileGrid ? (fileView as FileGrid).columns : 1;
        event.accepted = true;
        if (menu.open && event.key === Qt.Key_Escape)
            menu.open = false;
        else if (alt && event.key === Qt.Key_Left)
            go(-1);
        else if (alt && event.key === Qt.Key_Right)
            go(1);
        else if (alt && event.key === Qt.Key_Up)
            goUp();
        else if (alt && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter))
            trigger("details");
        else if (control && shift && event.key === Qt.Key_N)
            trigger("newFolder");
        else if (control && event.key === Qt.Key_A)
            folder.selectAll();
        else if (control && event.key === Qt.Key_C)
            trigger("copy");
        else if (control && event.key === Qt.Key_X)
            trigger("cut");
        else if (control && event.key === Qt.Key_V)
            trigger("paste");
        else if (control && event.key === Qt.Key_F)
            toolbar.focusSearch();
        else if (control && event.key === Qt.Key_H)
            folder.showHidden = !folder.showHidden;
        else if (event.key === Qt.Key_Left)
            move(-1, shift);
        else if (event.key === Qt.Key_Right)
            move(1, shift);
        else if (event.key === Qt.Key_Up)
            move(-columns, shift);
        else if (event.key === Qt.Key_Down)
            move(columns, shift);
        else if (event.key === Qt.Key_Home)
            move(-folder.count, shift);
        else if (event.key === Qt.Key_End)
            move(folder.count, shift);
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
            openSelected();
        else if (event.key === Qt.Key_Delete)
            trigger("trash");
        else if (event.key === Qt.Key_F2)
            trigger("rename");
        else if (event.key === Qt.Key_F5)
            folder.refresh();
        else if (event.key === Qt.Key_Backspace)
            go(-1);
        else if (event.key === Qt.Key_Escape)
            folder.clearSelection();
        else if (!control && !alt && event.text.trim().length > 0) {
            typed += event.text;
            typedReset.restart();
            const row = folder.findByPrefix(typed);
            if (row >= 0) {
                folder.select(row);
                showRow(row);
            }
        } else
            event.accepted = false;
    }

    Timer {
        id: typedReset

        interval: 900
        onTriggered: root.typed = ""
    }

    FolderModel {
        id: folder

        onRevealed: row => {
            root.cursor = row;
            root.showRow(row);
        }
        onSelectionChanged: if (selectedCount <= 1) root.cursor = currentIndex
    }

    Connections {
        target: FileManager

        function onFailed(message: string) {
            messageDialog.show(message);
        }

        function onFinished(paths: list<string>) {
            const here = paths.filter(path => FileManager.parentFolder(path) === folder.path);
            if (here.length > 0)
                folder.selectPaths(here);
            freeSpace.refresh();
        }
    }

    Connections {
        target: Disks

        function onVolumesChanged() {
            // Açık klasörün belleği çıkarıldı
            if (FileManager.isOnDisk(folder.path) && !FileManager.exists(folder.path))
                root.navigate(FileManager.home);
        }

        function onMountFinished(id: string, error: string) {
            if (id !== root.pendingDisk)
                return;
            root.pendingDisk = "";
            if (error.length > 0)
                messageDialog.show(error);
            else
                openMounted.id = id;
        }

        function onEjectFinished(id: string, error: string) {
            if (error.length > 0)
                messageDialog.show(error);
        }
    }

    // Belleğin klasörü, bağlama cevabından biraz sonra gelen listede yazar
    QtObject {
        id: openMounted

        property string id
        readonly property string path: Disks.volumes.find(volume => volume.id === id)?.path ?? ""

        onPathChanged: {
            if (path.length === 0)
                return;
            root.navigate(path);
            Qt.callLater(() => openMounted.id = "");
        }
    }

    DragPreview {
        id: dragPreview
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.color.surfaceWindow
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Sidebar {
            Layout.fillHeight: true
            Layout.preferredWidth: 200
            path: folder.path
            volumes: Disks.volumes
            onOpened: path => root.navigate(path)
            onDiskOpened: volume => root.openDisk(volume)
            onDiskEjected: volume => Disks.eject(volume.id)
            onDiskMenuRequested: (volume, position) => root.openDiskMenu(volume, mapToItem(root, position))
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Toolbar {
                id: toolbar

                Layout.fillWidth: true
                model: folder
                view: root.view
                canGoBack: root.position > 0
                canGoForward: root.position < root.history.length - 1
                onBackClicked: root.go(-1)
                onForwardClicked: root.go(1)
                onOpened: path => root.navigate(path)
                onViewRequested: view => root.viewRequested(view)
                onNewFolderClicked: root.trigger("newFolder")
                onRestoreClicked: root.trigger("restore")
                onEmptyTrashClicked: messageDialog.ask(qsTr("Çöp kutusu boşaltılsın mı?"),
                                                       qsTr("%1 öğe kalıcı olarak silinir. Bu geri alınamaz.").arg(folder.count),
                                                       qsTr("Boşalt"), () => FileManager.emptyTrash())
                onSearchLeft: root.focusFiles()
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: Theme.color.border
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                Loader {
                    id: loader

                    anchors.fill: parent
                    anchors.leftMargin: folder.trash || root.view === "list" ? 0 : 12
                    anchors.rightMargin: anchors.leftMargin
                    focus: true
                    sourceComponent: folder.trash || root.view === "list" ? listView : gridView
                    onLoaded: (item as Item).forceActiveFocus()
                }

                Label {
                    anchors.centerIn: parent
                    visible: folder.count === 0
                    text: folder.error.length > 0 ? folder.error
                        : folder.searching ? qsTr("Aranıyor…")
                        : folder.query.length > 0 ? qsTr("Sonuç yok")
                        : folder.trash ? qsTr("Çöp kutusu boş") : qsTr("Bu klasör boş")
                    color: Theme.color.textSecondary
                }

                DropArea {
                    anchors.fill: parent
                    z: -1
                    enabled: !folder.trash
                    keys: ["text/uri-list"]
                    onDropped: event => {
                        event.accept(Qt.MoveAction);
                        FileManager.drop(event.urls, folder.path);
                    }
                }

                JobCard {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 12
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: Theme.color.border
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 31
                Layout.leftMargin: 18
                Layout.rightMargin: 18

                Label {
                    Layout.fillWidth: true
                    text: folder.selectedCount === 0 ? qsTr("%1 öğe").arg(folder.count)
                        : [qsTr("%1 öğe seçili").arg(folder.selectedCount), folder.selectedSize]
                              .filter(part => part.length > 0).join(" · ")
                    color: Theme.color.textSecondary
                    font.pixelSize: Theme.font.small
                }

                Label {
                    id: freeSpace

                    function refresh() {
                        text = folder.path.length > 0 ? FileManager.freeSpace(folder.path) : "";
                    }

                    color: Theme.color.textSecondary
                    font.pixelSize: Theme.font.small

                    Connections {
                        target: folder

                        function onPathChanged() {
                            freeSpace.refresh();
                        }
                    }
                }
            }
        }
    }

    Component {
        id: gridView

        FileGrid {
            files: folder
            renamingPath: root.renamingPath
            onOpened: row => root.openRow(row)
            onMenuRequested: position => root.openMenu(mapToItem(root, position))
            onFileDragPrepared: icon => dragPreview.prepare(folder.selectedPaths(), icon)
            onFileDragStarted: if (!folder.trash) dragPreview.start()
            onFileDragEnded: dragPreview.cancel()
            onRenamed: (path, name) => root.rename(path, name)
            onRenameCancelled: {
                root.renamingPath = "";
                root.focusFiles();
            }
        }
    }

    Component {
        id: listView

        FileList {
            files: folder
            renamingPath: root.renamingPath
            onOpened: row => root.openRow(row)
            onMenuRequested: position => root.openMenu(mapToItem(root, position))
            onFileDragPrepared: icon => dragPreview.prepare(folder.selectedPaths(), icon)
            onFileDragStarted: if (!folder.trash) dragPreview.start()
            onFileDragEnded: dragPreview.cancel()
            onRenamed: (path, name) => root.rename(path, name)
            onRenameCancelled: {
                root.renamingPath = "";
                root.focusFiles();
            }
        }
    }

    FileMenu {
        id: menu

        property var volume: null

        selected: folder.selectedCount
        trash: folder.trash
        onTriggered: action => root.trigger(action)
    }

    DetailsDialog {
        id: detailsDialog

        onOpenChanged: if (!open) root.focusFiles()
    }

    ConflictDialog {
        onOpenChanged: if (!open) root.focusFiles()
    }

    OpenDialogs {
        id: openDialogs

        store: StoreCatalog
        onCommandRequested: command => FileManager.start(command)
        onOpenChanged: if (!open) root.focusFiles()
    }

    MessageDialog {
        id: messageDialog

        onOpenChanged: if (!open) root.focusFiles()
    }
}
