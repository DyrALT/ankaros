// Dosya açmanın iletişim pencereleri (Figma: "Faz 7 · Dosya açma"): neyle açılsın, uygulama gerekiyor,
// arşiv şifresi. Dosyalar ve masaüstü kullanır. Bir dosya açılamayınca ya da arşiv şifre isteyince
// kendiliğinden görünür, "Birlikte aç" menüsü openWith'i çağırır.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.UI

Item {
    id: root

    // StoreCatalog. Ankaros.Files servisleri bilmediği için dışarıdan verilir.
    property var store: null
    readonly property bool open: openWithDialog.open || missingDialog.open || passwordDialog.open

    property string path
    readonly property string fileName: path.slice(path.lastIndexOf("/") + 1)

    signal commandRequested(command: list<string>)

    function openWith(path: string) {
        choose(path, FileManager.openers(path));
    }

    // apps: { id, name }, varsayılan başta. Boşsa mağazadan önerilir. Uzunluğa openWith'te bakılmaz: Qt 6.9,
    // C++'tan dönen listenin length'ini okurken çöküyor, var parametrede sorun yok.
    function choose(path: string, apps: var) {
        if (apps.length === 0) {
            showMissing(path);
            return;
        }
        root.path = path;
        openWithDialog.apps = apps;
        openWithDialog.chosen = apps[0].id;
        openWithDialog.remember = false;
        openWithDialog.open = true;
    }

    function showMissing(path: string) {
        root.path = path;
        missingDialog.open = true;
    }

    function askPassword(path: string, wrong: bool) {
        root.path = path;
        passwordField.clear();
        passwordField.error = wrong;
        passwordDialog.wrong = wrong;
        passwordDialog.open = true;
        passwordField.focusInput();
    }

    function run(command: list<string>) {
        openWithDialog.open = false;
        missingDialog.open = false;
        if (command.length > 0)
            commandRequested(command);
    }

    function searchStore() {
        run(["ankaros-packages", "--search", FileManager.storeQuery(root.path)]);
    }

    anchors.fill: parent

    Connections {
        target: FileManager

        function onOpenerMissing(path: string) {
            root.showMissing(path);
        }

        function onPasswordNeeded(path: string, wrong: bool) {
            root.askPassword(path, wrong);
        }
    }

    ModalDialog {
        id: openWithDialog

        property var apps: []
        property string chosen
        property bool remember: false

        function accept() {
            root.run(FileManager.openWith(root.path, chosen, remember));
        }

        function move(step: int) {
            const index = apps.findIndex(app => app.id === chosen);
            chosen = apps[Math.max(0, Math.min(apps.length - 1, index + step))].id;
        }

        title: qsTr("“%1” neyle açılsın?").arg(root.fileName)
        Keys.onReturnPressed: accept()
        Keys.onEnterPressed: accept()
        Keys.onUpPressed: move(-1)
        Keys.onDownPressed: move(1)

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8

            Repeater {
                model: openWithDialog.apps

                Rectangle {
                    id: option

                    required property var modelData
                    required property int index
                    readonly property bool selected: openWithDialog.chosen === modelData.id
                    readonly property string kind: root.store?.apps.find(app => app.name === modelData.name)?.kind ?? ""

                    Layout.fillWidth: true
                    implicitHeight: 60
                    radius: 14
                    color: selected ? Theme.color.accentSoft : Theme.color.surfaceHover
                    border.width: selected ? 1.5 : 0
                    border.color: Theme.color.accent

                    MouseArea {
                        anchors.fill: parent
                        onClicked: openWithDialog.chosen = option.modelData.id
                        onDoubleClicked: openWithDialog.accept()
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 12

                        AppIcon {
                            size: 40
                            app: option.modelData.name
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                text: option.modelData.name
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }

                            Label {
                                Layout.fillWidth: true
                                visible: text.length > 0
                                text: [option.kind, option.index === 0 ? qsTr("Varsayılan") : ""]
                                          .filter(part => part.length > 0).join(" · ")
                                color: Theme.color.textSecondary
                                font.pixelSize: Theme.font.small
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }

            HoverButton {
                Layout.fillWidth: true
                implicitHeight: 40
                radius: Theme.radius.sm
                onClicked: root.searchStore()

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 12

                    Icon {
                        name: "plus"
                        size: 16
                    }

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Mağazada başka uygulama bul")
                    }

                    Icon {
                        name: "chevronRight"
                        size: 14
                    }
                }
            }
        }

        MouseArea {
            Layout.fillWidth: true
            implicitHeight: 24
            onClicked: openWithDialog.remember = !openWithDialog.remember

            RowLayout {
                anchors.fill: parent
                spacing: 10

                CheckMark {
                    checked: openWithDialog.remember
                }

                Label {
                    Layout.fillWidth: true
                    text: qsTr("%1 dosyalarını hep bununla aç").arg(FileManager.typeName(root.path))
                    elide: Text.ElideRight
                }
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 10

            PushButton {
                primary: false
                text: qsTr("Vazgeç")
                onClicked: openWithDialog.open = false
            }

            PushButton {
                text: qsTr("Aç")
                onClicked: openWithDialog.accept()
            }
        }
    }

    ModalDialog {
        id: missingDialog

        title: qsTr("“%1” için uygulama gerekiyor").arg(root.fileName)

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8

            Repeater {
                model: missingDialog.open && root.store ? FileManager.suggestedApps(root.path) : []

                StoreCard {
                    required property string modelData

                    Layout.fillWidth: true
                    entry: root.store.entry(modelData)
                    // Onay ve şifre Paket Merkezi'nde istenir
                    onInstallRequested: root.run(["ankaros-packages", "--install", modelData])
                    onClicked: root.run(["ankaros-packages", "--app", modelData])
                }
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 10

            PushButton {
                primary: false
                text: qsTr("Mağazada ara")
                onClicked: root.searchStore()
            }

            PushButton {
                text: qsTr("Kapat")
                onClicked: missingDialog.open = false
            }
        }
    }

    ModalDialog {
        id: passwordDialog

        property bool wrong: false

        function accept() {
            if (passwordField.text.length === 0)
                return;
            const password = passwordField.text;
            open = false;
            FileManager.extract(root.path, password);
        }

        title: qsTr("“%1” şifreli").arg(root.fileName)
        onOpenChanged: if (!open) passwordField.clear()

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6

            Label {
                text: qsTr("Şifre")
                color: Theme.color.textSecondary
                font.pixelSize: Theme.font.small
            }

            InputField {
                id: passwordField

                Layout.fillWidth: true
                password: true
                onAccepted: passwordDialog.accept()
            }

            Label {
                visible: passwordDialog.wrong
                text: qsTr("Şifre yanlış")
                color: Theme.color.windowClose
                font.pixelSize: Theme.font.small
                font.weight: Font.Medium
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 10

            PushButton {
                primary: false
                text: qsTr("Vazgeç")
                onClicked: passwordDialog.open = false
            }

            PushButton {
                enabled: passwordField.text.length > 0
                text: qsTr("Çıkar")
                onClicked: passwordDialog.accept()
            }
        }
    }
}
