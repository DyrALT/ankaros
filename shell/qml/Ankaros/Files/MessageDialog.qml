// Hata bildirimi ya da onay sorusu. action boşsa yalnızca "Tamam" düğmesi vardır.
import QtQuick
import QtQuick.Layouts

import Ankaros.UI

ModalDialog {
    id: root

    property string message
    property string action
    property var callback: null

    function show(message: string) {
        root.message = message;
        title = "";
        action = "";
        callback = null;
        open = true;
    }

    function ask(title: string, message: string, action: string, callback: var) {
        root.title = title;
        root.message = message;
        root.action = action;
        root.callback = callback;
        open = true;
    }

    function accept() {
        open = false;
        if (callback)
            callback();
    }

    Keys.onReturnPressed: accept()
    Keys.onEnterPressed: accept()

    Label {
        Layout.fillWidth: true
        text: root.message
        wrapMode: Text.Wrap
    }

    RowLayout {
        Layout.alignment: Qt.AlignRight
        spacing: 10

        PushButton {
            visible: root.action.length > 0
            primary: false
            text: qsTr("Vazgeç")
            onClicked: root.open = false
        }

        PushButton {
            text: root.action.length > 0 ? root.action : qsTr("Tamam")
            onClicked: root.accept()
        }
    }
}
