// Dosyanın adını yerinde değiştirme kutusu. Uzantı seçili gelmez: yazınca yalnızca ad değişir.
import QtQuick

import Ankaros.UI

Rectangle {
    id: root

    property string name
    property bool folder: false
    property bool finished: false

    signal accepted(name: string)
    signal cancelled

    function finish(accept: bool) {
        if (finished)
            return;
        finished = true;
        if (accept)
            accepted(input.text);
        else
            cancelled();
    }

    implicitWidth: Math.max(60, input.contentWidth + 18)
    implicitHeight: 24
    radius: 7
    color: Theme.color.surfaceWindow
    border.color: Theme.color.accent
    border.width: 2

    TextInput {
        id: input

        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        verticalAlignment: TextInput.AlignVCenter
        text: root.name
        color: Theme.color.textPrimary
        selectionColor: Theme.color.accentSoft
        selectedTextColor: Theme.color.textPrimary
        selectByMouse: true
        clip: true
        font.family: Theme.font.family
        font.pixelSize: Theme.font.small
        Keys.onReturnPressed: root.finish(true)
        Keys.onEnterPressed: root.finish(true)
        Keys.onEscapePressed: root.finish(false)
        // Başka yere tıklamak adı kaydeder (Finder gibi)
        onActiveFocusChanged: if (!activeFocus) root.finish(true)
        Component.onCompleted: {
            forceActiveFocus();
            const dot = root.folder ? -1 : text.lastIndexOf(".");
            if (dot > 0)
                select(0, dot);
            else
                selectAll();
        }
    }
}
