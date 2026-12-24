// Açılamayan uygulamalar (Figma: "Faz 7 · Günlük pürüzler"): alt çubuğun üstünde, sağda kartlar.
pragma ComponentBehavior: Bound

import QtQuick

import Ankaros.UI

Column {
    id: root

    property bool locked: false
    // Gösterilen kartlar: [{ app, command }, ...]. Uygulama başına bir kart
    property var failures: []

    signal retryRequested(command: list<string>)

    function show(app: string, command: list<string>) {
        failures = failures.filter(item => item.app !== app).concat([{ app: app, command: command }]);
    }

    function hide(app: string) {
        failures = failures.filter(item => item.app !== app);
    }

    width: 360
    spacing: 10
    visible: !locked

    Repeater {
        model: root.failures

        NoticeCard {
            id: card

            required property var modelData

            width: root.width
            title: qsTr("%1 açılamadı").arg(modelData.app)
            detail: qsTr("Açılırken kapandı")
            action: qsTr("Yeniden dene")
            onDismissed: root.hide(modelData.app)
            onActionClicked: {
                const command = modelData.command;
                root.hide(modelData.app);
                root.retryRequested(command);
            }

            AppIcon {
                app: card.modelData.app
                size: 26
            }
        }
    }
}
