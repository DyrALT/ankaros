// Dosyaların ızgara görünümü. Boş yerden sürüklemek dikdörtgenle seçer.
pragma ComponentBehavior: Bound

import QtQuick

import Ankaros.Files
import Ankaros.UI

GridView {
    id: root

    required property FolderModel files
    property string renamingPath

    readonly property int columns: Math.max(1, Math.floor(width / cellWidth))

    signal opened(row: int)
    signal menuRequested(position: point)
    signal fileDragPrepared(icon: string)
    signal fileDragStarted
    signal fileDragEnded
    signal renamed(path: string, name: string)
    signal renameCancelled

    model: files
    cellWidth: Math.floor(width / Math.max(1, Math.floor(width / 120)))
    cellHeight: 111
    topMargin: 12
    bottomMargin: 12
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    // Sürüklemek dosyaları taşır ya da seçer, liste tekerlekle kayar
    interactive: false

    WheelHandler {
        onWheel: event => {
            const delta = event.pixelDelta.y !== 0 ? event.pixelDelta.y : event.angleDelta.y;
            const top = root.originY - root.topMargin;
            const bottom = Math.max(top, root.originY + root.contentHeight + root.bottomMargin - root.height);
            root.contentY = Math.max(top, Math.min(bottom, root.contentY - delta));
        }
    }

    MouseArea {
        id: background

        property point start
        property var base: []

        // GridView'ın çocukları içerikle kaymaz, bu alan hep görünen bölgeyi kaplar
        parent: root
        anchors.fill: parent
        z: -1
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: mouse => {
            root.forceActiveFocus();
            const keep = mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier);
            if (!keep)
                root.files.clearSelection();
            if (mouse.button === Qt.RightButton) {
                root.menuRequested(Qt.point(mouse.x, mouse.y));
                return;
            }
            base = keep ? root.files.selectedPaths() : [];
            start = Qt.point(mouse.x, mouse.y + root.contentY);
            band.end = start;
            band.visible = true;
        }
        onPositionChanged: mouse => {
            if (!band.visible)
                return;
            band.end = Qt.point(Math.max(0, Math.min(width, mouse.x)),
                                Math.max(0, Math.min(height, mouse.y)) + root.contentY);
            const rows = [];
            const left = Math.floor(Math.min(start.x, band.end.x) / root.cellWidth);
            const right = Math.min(root.columns - 1, Math.floor(Math.max(start.x, band.end.x) / root.cellWidth));
            const top = Math.max(0, Math.floor((Math.min(start.y, band.end.y) - root.originY) / root.cellHeight));
            const bottom = Math.floor((Math.max(start.y, band.end.y) - root.originY) / root.cellHeight);
            for (let line = top; line <= bottom; ++line) {
                for (let column = left; column <= right; ++column)
                    rows.push(line * root.columns + column);
            }
            root.files.selectRows(rows, base);
        }
        onReleased: band.visible = false
        onCanceled: band.visible = false
    }

    Rectangle {
        id: band

        property point end

        parent: root
        visible: false
        x: Math.min(background.start.x, end.x)
        y: Math.min(background.start.y, end.y) - root.contentY
        width: Math.abs(end.x - background.start.x)
        height: Math.abs(end.y - background.start.y)
        radius: 4
        color: Theme.color.accentSoft
        border.color: Theme.color.accent
    }

    delegate: Item {
        id: cell

        required property int index
        required property string path
        required property string name
        required property string icon
        required property bool folder
        required property bool selected

        width: root.cellWidth
        height: root.cellHeight

        FileTile {
            id: tile

            anchors.centerIn: parent
            name: cell.name
            icon: cell.icon
            folder: cell.folder
            selected: cell.selected
            hovered: mouse.containsMouse
            dropTarget: drop.containsDrag
            renaming: root.renamingPath === cell.path
            onRenamed: name => root.renamed(cell.path, name)
            onRenameCancelled: root.renameCancelled()

            FileMouseArea {
                id: mouse

                anchors.fill: parent
                enabled: !tile.renaming
                model: root.files
                row: cell.index
                onPressed: root.forceActiveFocus()
                onOpened: root.opened(cell.index)
                onMenuRequested: position => root.menuRequested(mapToItem(root, position))
                onDragPrepared: root.fileDragPrepared(cell.icon)
                onDragStarted: root.fileDragStarted()
                onDragEnded: root.fileDragEnded()
            }

            DropArea {
                id: drop

                anchors.fill: parent
                enabled: cell.folder && !root.files.trash && !cell.selected
                keys: ["text/uri-list"]
                onDropped: event => {
                    event.accept(Qt.MoveAction);
                    FileManager.drop(event.urls, cell.path);
                }
            }
        }
    }
}
