// Pencerenin içeriği: kenar çubuğu, seçili sayfa ve iletişim pencereleri (Figma: "Faz 5 · Paket Merkezi").
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.System
import Ankaros.UI

Rectangle {
    id: root

    property string page: "apps"
    // Windows katmanı kurulunca açılacak program
    property string pendingFile
    readonly property var windowsLayer: Packages.layers.find(item => item.id === "windows") ?? null
    readonly property bool windowsReady: (windowsLayer?.installed ?? false) && Packages.job.kind === undefined

    // Paket kurulur, Windows programı kullanıcının yetkisiyle açılır. Katmanı yoksa önce o kurulur.
    function openFile(path: string) {
        pendingFile = "";
        if (!Packages.isWindowsFile(path)) {
            passwordDialog.install(path);
        } else if (windowsReady) {
            Packages.openWindowsFile(path);
        } else {
            // Katman kurulunca (ya da servisin katman listesi gelince) açılır
            if (windowsLayer && !windowsLayer.installed) {
                passwordDialog.layerAction("katman-kur", windowsLayer);
                // İlerleme ve hata katmanın satırında görünür
                page = "layers";
            }
            pendingFile = path;
        }
    }

    onWindowsReadyChanged: {
        if (!windowsReady || pendingFile.length === 0)
            return;
        const path = pendingFile;
        pendingFile = "";
        Packages.openWindowsFile(path);
    }

    Connections {
        target: Packages

        function onFailureChanged() {
            root.pendingFile = "";
        }
    }

    readonly property var pages: [
        { id: "apps", label: qsTr("Uygulamalar") },
        { id: "layers", label: qsTr("Katmanlar") }
    ]

    // Önizleme ve ekran görüntüleri için (--dialog)
    function openDialog(name: string) {
        if (name === "pick")
            pickDialog.show();
        else if (name === "install" && Packages.files().length > 0)
            root.openFile(Packages.files()[0].path);
        else if (name === "remove" && Packages.apps.length > 0)
            passwordDialog.remove(Packages.apps[0]);
    }

    color: Theme.color.surfaceWindow

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 200
            color: Theme.color.surfaceSidebar

            Column {
                anchors.fill: parent
                anchors.margins: 10
                anchors.topMargin: 8
                spacing: 2

                Repeater {
                    model: root.pages

                    Rectangle {
                        id: item

                        required property var modelData
                        readonly property bool current: root.page === modelData.id

                        width: parent.width
                        height: 34
                        radius: Theme.radius.sm
                        color: current ? Theme.color.accentSoft
                                       : hover.hovered ? Theme.color.surfaceHover : "transparent"

                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            x: 10
                            text: item.modelData.label
                            color: item.current ? Theme.color.accent : Theme.color.textPrimary
                            font.weight: item.current ? Font.DemiBold : Font.Normal
                        }

                        HoverHandler {
                            id: hover
                        }

                        TapHandler {
                            onTapped: root.page = item.modelData.id
                        }
                    }
                }
            }
        }

        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: root.page === "layers" ? layersPage : appsPage
        }
    }

    Component {
        id: appsPage

        AppsPage {
            onInstallRequested: pickDialog.show()
            onRemoveRequested: app => passwordDialog.remove(app)
            onRetryRequested: failure => passwordDialog.retry(failure)
            onDetailsRequested: failure => detailsDialog.show(failure)
        }
    }

    Component {
        id: layersPage

        LayersPage {
            onActionRequested: (kind, layer) => {
                root.pendingFile = "";
                passwordDialog.layerAction(kind, layer);
            }
            onDetailsRequested: failure => detailsDialog.show(failure)
        }
    }

    PickDialog {
        id: pickDialog

        onPicked: path => root.openFile(path)
    }

    PasswordDialog {
        id: passwordDialog
    }

    ModalDialog {
        id: detailsDialog

        property string message

        function show(failure: var) {
            title = failure.title;
            message = failure.message;
            open = true;
        }

        Label {
            Layout.fillWidth: true
            text: detailsDialog.message
            wrapMode: Text.Wrap
        }

        PushButton {
            Layout.alignment: Qt.AlignRight
            text: qsTr("Kapat")
            onClicked: detailsDialog.open = false
        }
    }
}
