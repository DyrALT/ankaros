// Pencerenin içeriği: kenar çubuğu, seçili sayfa ve iletişim pencereleri (Figma: "Faz 5 · Paket Merkezi").
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.System
import Ankaros.UI

Rectangle {
    id: root

    property string page: "apps"

    readonly property var pages: [
        { id: "apps", label: qsTr("Uygulamalar") },
        { id: "layers", label: qsTr("Katmanlar") }
    ]

    // Önizleme ve ekran görüntüleri için (--dialog)
    function openDialog(name: string) {
        if (name === "pick")
            pickDialog.show();
        else if (name === "install" && Packages.files().length > 0)
            passwordDialog.install(Packages.files()[0].path);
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
            onActionRequested: (kind, layer) => passwordDialog.layerAction(kind, layer)
            onDetailsRequested: failure => detailsDialog.show(failure)
        }
    }

    PickDialog {
        id: pickDialog

        onPicked: path => passwordDialog.install(path)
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
