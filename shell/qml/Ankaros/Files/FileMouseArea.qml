// Bir dosyanın fare davranışı: tıklayınca seçilir (Ctrl ekler, Shift aralık seçer), çift tıklayınca
// açılır, sürüklenir, sağ tıklayınca menüsü açılır. Izgara, liste ve masaüstü kullanır.
import QtQuick

MouseArea {
    id: root

    required property FolderModel model
    required property int row

    property point pressPoint
    property bool dragging: false
    // Seçili bir dosyaya basıldı: sürüklenmezse bırakınca yalnızca o seçilir
    property bool selectOnRelease: false

    signal opened
    signal menuRequested(position: point)
    // Basılınca: sürükleme resmi hazırlanabilir
    signal dragPrepared
    signal dragStarted
    // Masaüstünde: sürükleme burada sürer. Uygulamada Drag devralır, bunlar gelmez.
    signal dragMoved(position: point)
    signal dragEnded(position: point, cancelled: bool)

    acceptedButtons: Qt.LeftButton | Qt.RightButton
    hoverEnabled: true
    preventStealing: true

    onPressed: mouse => {
        dragging = false;
        selectOnRelease = false;
        pressPoint = Qt.point(mouse.x, mouse.y);
        if (mouse.button === Qt.RightButton) {
            if (!model.isSelected(row))
                model.select(row);
            menuRequested(pressPoint);
            return;
        }
        if (mouse.modifiers & Qt.ControlModifier)
            model.toggle(row);
        else if (mouse.modifiers & Qt.ShiftModifier)
            model.selectTo(row);
        else if (model.isSelected(row))
            selectOnRelease = true;
        else
            model.select(row);
        if (model.isSelected(row))
            dragPrepared();
    }
    onPositionChanged: mouse => {
        if (dragging) {
            dragMoved(Qt.point(mouse.x, mouse.y));
            return;
        }
        if (!(mouse.buttons & Qt.LeftButton) || !model.isSelected(row))
            return;
        if (Math.hypot(mouse.x - pressPoint.x, mouse.y - pressPoint.y) < 8)
            return;
        dragging = true;
        selectOnRelease = false;
        dragStarted();
    }
    onReleased: mouse => {
        if (dragging)
            dragEnded(Qt.point(mouse.x, mouse.y), false);
        dragging = false;
        if (selectOnRelease)
            model.select(row);
        selectOnRelease = false;
    }
    onCanceled: {
        if (dragging)
            dragEnded(pressPoint, true);
        dragging = false;
        selectOnRelease = false;
    }
    onDoubleClicked: mouse => {
        if (mouse.button === Qt.LeftButton && !(mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)))
            opened();
    }
}
