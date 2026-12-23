// Masaüstündeki dosyalar (~/Masaüstü): sağ üstten aşağı doğru dizilir. Dosyalar uygulamasıyla aynı
// parçaları kullanır (Ankaros.Files). Boş yere basmak seçimi bırakır, sağ tık masaüstü menüsünü ister.
pragma ComponentBehavior: Bound

import QtQuick

import Ankaros.Files
import Ankaros.UI

FocusScope {
    id: root

    property bool filesVisible: true
    // Menü ve iletişim pencerelerinin yerleştiği, pencerelerin üstündeki katman
    required property Item overlay
    // StoreCatalog: açacak uygulaması olmayan dosyalarda önerilenler
    property var store: null
    // Sağ alttaki USB kartlarının yüksekliği, ilerleme kartı onların üstünde durur
    property real cardInset: 0
    // Üstüne dosya sürüklenen klasör
    property string dropFolder
    property string renamingPath
    property string typed
    // Menü ya da iletişim penceresi açık: tıklamalar pencerelere ait değil
    readonly property bool busy: menu.open || detailsDialog.open || conflictDialog.open || messageDialog.open
                                 || openDialogs.open
    readonly property int margin: 12
    readonly property int perColumn: Math.max(1, Math.floor(grid.height / grid.cellHeight))

    signal menuRequested(position: point)
    signal activated
    signal commandRequested(command: list<string>)
    signal dragStarted(uriList: string)
    signal dragMoved(position: point)
    signal dragEnded(position: point)

    function activate() {
        forceActiveFocus();
        activated();
    }

    function rowAt(position: point): int {
        const inGrid = grid.mapFromItem(null, position);
        return grid.indexAt(inGrid.x + grid.contentX, inGrid.y + grid.contentY);
    }

    // Sahnedeki noktada bir klasör varsa yolu
    function folderAt(position: point): string {
        const row = rowAt(position);
        return row >= 0 && files.isFolder(row) ? files.pathAt(row) : "";
    }

    function drop(urls: list<url>, position: point) {
        const folder = folderAt(position);
        FileManager.drop(urls, folder.length > 0 ? folder : files.path);
        dropFolder = "";
    }

    function draggedUrls(): list<url> {
        return FileManager.urls(preview.paths);
    }

    function openSelected() {
        for (const path of files.selectedPaths()) {
            const command = FileManager.isFolder(path) ? ["ankaros-files", path] : FileManager.openCommand(path);
            if (command.length > 0)
                commandRequested(command);
        }
    }

    function create(path: string) {
        if (path.length === 0)
            return;
        activate();
        files.selectPaths([path]);
        renamingPath = path;
    }

    function rename(path: string, name: string) {
        const renamed = FileManager.rename(path, name);
        renamingPath = "";
        files.selectPaths([renamed.length > 0 ? renamed : path]);
    }

    function trigger(action: string) {
        const paths = files.selectedPaths();
        if (action === "open")
            openSelected();
        else if (action === "openWith" && paths.length === 1)
            openDialogs.openWith(paths[0]);
        else if (action === "extract" && paths.length === 1)
            FileManager.extract(paths[0]);
        else if (action === "compress" && paths.length > 0)
            FileManager.compress(paths);
        else if (action === "cut" || action === "copy")
            FileManager.copyToClipboard(paths, action === "cut");
        else if (action === "paste")
            FileManager.paste(files.path);
        else if (action === "rename" && paths.length === 1)
            renamingPath = paths[0];
        else if (action === "trash" && paths.length > 0)
            FileManager.moveToTrash(paths);
        else if (action === "newFolder")
            create(FileManager.newFolder(files.path));
        else if (action === "newTextFile")
            create(FileManager.newTextFile(files.path));
        else if (action === "details" && paths.length > 0)
            detailsDialog.show(paths[0]);
    }

    function move(step: int, extend: bool) {
        if (files.count === 0)
            return;
        const from = files.currentIndex;
        const row = from < 0 ? 0 : Math.max(0, Math.min(files.count - 1, from + step));
        if (extend)
            files.selectTo(row);
        else
            files.select(row);
    }

    visible: filesVisible

    Keys.onPressed: event => {
        const control = event.modifiers & Qt.ControlModifier;
        const shift = event.modifiers & Qt.ShiftModifier;
        event.accepted = true;
        if (menu.open && event.key === Qt.Key_Escape)
            menu.open = false;
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
            trigger(event.modifiers & Qt.AltModifier ? "details" : "open");
        else if (control && shift && event.key === Qt.Key_N)
            trigger("newFolder");
        else if (control && event.key === Qt.Key_A)
            files.selectAll();
        else if (control && event.key === Qt.Key_C)
            trigger("copy");
        else if (control && event.key === Qt.Key_X)
            trigger("cut");
        else if (control && event.key === Qt.Key_V)
            trigger("paste");
        else if (event.key === Qt.Key_Delete)
            trigger("trash");
        else if (event.key === Qt.Key_F2)
            trigger("rename");
        else if (event.key === Qt.Key_Up)
            move(-1, shift);
        else if (event.key === Qt.Key_Down)
            move(1, shift);
        else if (event.key === Qt.Key_Left)
            move(perColumn, shift);
        else if (event.key === Qt.Key_Right)
            move(-perColumn, shift);
        else if (event.key === Qt.Key_Escape && files.selectedCount > 0)
            files.clearSelection();
        else if (!control && !(event.modifiers & (Qt.AltModifier | Qt.MetaModifier)) && event.text.trim().length > 0) {
            typed += event.text;
            typedReset.restart();
            const row = files.findByPrefix(typed);
            if (row >= 0)
                files.select(row);
        } else
            event.accepted = false;
    }

    Timer {
        id: typedReset

        interval: 900
        onTriggered: root.typed = ""
    }

    FolderModel {
        id: files

        path: root.filesVisible ? FileManager.desktop : ""
    }

    Connections {
        target: FileManager

        function onFailed(message: string) {
            messageDialog.show(message);
        }

        function onFinished(paths: list<string>) {
            const here = paths.filter(path => FileManager.parentFolder(path) === files.path);
            if (here.length > 0)
                files.selectPaths(here);
        }
    }

    MouseArea {
        id: background

        property point start
        property var base: []

        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: mouse => {
            root.activate();
            const keep = mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier);
            if (!keep)
                files.clearSelection();
            // Basınca açılır: kısa tıklamalar yavaş çizimde TapHandler'da kaybolabiliyor
            if (mouse.button === Qt.RightButton) {
                root.menuRequested(mapToItem(null, mouse.x, mouse.y));
                return;
            }
            base = keep ? files.selectedPaths() : [];
            start = Qt.point(mouse.x, mouse.y);
            band.end = start;
            band.visible = true;
        }
        onPositionChanged: mouse => {
            if (!band.visible)
                return;
            band.end = Qt.point(Math.max(0, Math.min(width, mouse.x)), Math.max(0, Math.min(height, mouse.y)));
            // Sütunlar sağdan sola, satırlar yukarıdan aşağı
            const right = grid.x + grid.width;
            const first = Math.max(0, Math.floor((right - Math.max(start.x, band.end.x)) / grid.cellWidth));
            const last = Math.floor((right - Math.min(start.x, band.end.x)) / grid.cellWidth);
            const top = Math.max(0, Math.floor((Math.min(start.y, band.end.y) - grid.y) / grid.cellHeight));
            const bottom = Math.min(root.perColumn - 1,
                                    Math.floor((Math.max(start.y, band.end.y) - grid.y) / grid.cellHeight));
            const rows = [];
            for (let column = first; column <= last; ++column) {
                for (let line = top; line <= bottom; ++line)
                    rows.push(column * root.perColumn + line);
            }
            files.selectRows(rows, base);
        }
        onReleased: band.visible = false
        onCanceled: band.visible = false
    }

    GridView {
        id: grid

        anchors.fill: parent
        anchors.margins: root.margin
        model: files
        flow: GridView.FlowTopToBottom
        layoutDirection: Qt.RightToLeft
        cellWidth: 120
        cellHeight: 111
        // Boş yere basış arkadaki alana geçsin
        interactive: false

        delegate: Item {
            id: cell

            required property int index
            required property string path
            required property string name
            required property string icon
            required property bool folder
            required property bool selected

            width: grid.cellWidth
            height: grid.cellHeight

            FileTile {
                id: tile

                anchors.centerIn: parent
                onDesktop: true
                name: cell.name
                icon: cell.icon
                folder: cell.folder
                selected: cell.selected
                hovered: mouse.containsMouse
                dropTarget: root.dropFolder === cell.path && !cell.selected
                renaming: root.renamingPath === cell.path
                onRenamed: name => {
                    root.rename(cell.path, name);
                    root.forceActiveFocus();
                }
                onRenameCancelled: {
                    root.renamingPath = "";
                    root.forceActiveFocus();
                }

                FileMouseArea {
                    id: mouse

                    anchors.fill: parent
                    enabled: !tile.renaming
                    model: files
                    row: cell.index
                    onPressed: root.activate()
                    onOpened: root.openSelected()
                    onMenuRequested: position => {
                        const paths = files.selectedPaths();
                        menu.archive = paths.length === 1 && FileManager.isArchive(paths[0]);
                        menu.canOpenWith = paths.length === 1 && FileManager.canOpenWith(paths[0]);
                        menu.show(mapToItem(root.overlay, position));
                    }
                    onDragPrepared: preview.setFiles(files.selectedPaths(), cell.icon)
                    onDragStarted: {
                        preview.position = mapToItem(root.overlay, pressPoint);
                        preview.visible = true;
                        root.dragStarted(FileManager.uriList(preview.paths));
                    }
                    onDragMoved: position => {
                        const scene = mapToItem(null, position);
                        preview.position = mapToItem(root.overlay, position);
                        root.dropFolder = root.folderAt(scene);
                        root.dragMoved(scene);
                    }
                    onDragEnded: (position, cancelled) => {
                        preview.visible = false;
                        root.dropFolder = "";
                        root.dragEnded(cancelled ? Qt.point(-1, -1) : mapToItem(null, position));
                    }
                }
            }
        }
    }

    Rectangle {
        id: band

        property point end

        visible: false
        x: Math.min(background.start.x, end.x)
        y: Math.min(background.start.y, end.y)
        width: Math.abs(end.x - background.start.x)
        height: Math.abs(end.y - background.start.y)
        radius: 4
        color: Theme.color.accentSoft
        border.color: Theme.color.accent
    }

    JobCard {
        parent: root.overlay
        x: parent.width - width - 12
        y: root.height - height - root.cardInset
    }

    DragPreview {
        id: preview

        property point position

        parent: root.overlay
        visible: false
        z: 1
        x: position.x - 20
        y: position.y - 24
    }

    FileMenu {
        id: menu

        parent: root.overlay
        selected: files.selectedCount
        onTriggered: action => root.trigger(action)
    }

    DetailsDialog {
        id: detailsDialog

        parent: root.overlay
        onOpenChanged: open ? root.activated() : root.forceActiveFocus()
    }

    ConflictDialog {
        id: conflictDialog

        parent: root.overlay
        onOpenChanged: open ? root.activated() : root.forceActiveFocus()
    }

    OpenDialogs {
        id: openDialogs

        parent: root.overlay
        store: root.store
        onCommandRequested: command => root.commandRequested(command)
        onOpenChanged: open ? root.activated() : root.forceActiveFocus()
    }

    MessageDialog {
        id: messageDialog

        parent: root.overlay
        onOpenChanged: open ? root.activated() : root.forceActiveFocus()
    }
}
