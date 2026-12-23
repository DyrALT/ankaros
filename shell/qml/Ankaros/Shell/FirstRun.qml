// İlk açılış: kullanılacak uygulamaların seçimi ve kurulumu (Figma: "Faz 7 · Mağaza", İlk açılış).
// Masaüstünün üstünü kaplar. Kullanıcı bitirince ya da "Şimdi değil" deyince done gelir, bir daha
// gösterilmez.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.UI

Item {
    id: root

    // Ankaros.System'in Packages ve StoreCatalog nesneleri, ağın durumu (Desktop.network)
    property var packages: null
    property var store: null
    property bool online: true
    // Arkasında bulanık görünecek öğe
    property Item backdrop

    // Seçilen kimlikler, "Kur"dan sonra kurulacak olanlar
    property var chosen: []
    property bool installing: false
    readonly property var offered: {
        const apps = store?.apps ?? [];
        return apps.filter(app => app.firstRun === "secili").concat(apps.filter(app => app.firstRun === "oner"));
    }
    readonly property bool layerInstalled: (packages?.layers ?? [])
        .some(layer => layer.id === "debian" && layer.installed)
    readonly property bool working: installing && ((packages?.pending ?? false) || packages?.job.kind === "depo-kur")
    readonly property int installedCount: chosen.filter(id => isInstalled(id)).length

    signal done
    signal networkRequested
    signal launchRequested(name: string)

    function isInstalled(id: string): bool {
        const name = store?.entry(id).package;
        return (packages?.apps ?? []).some(app => app.layerId === "debian" && app.package === name);
    }

    function toggle(id: string) {
        chosen = chosen.includes(id) ? chosen.filter(item => item !== id) : chosen.concat([id]);
    }

    function size(mb: int): string {
        return mb >= 1024 ? (mb / 1024).toFixed(1).replace(".", ",") + " GB" : mb + " MB";
    }

    function start() {
        if (password.text.length === 0 || packages.pending)
            return;
        // Yeniden denemede kurulmuş olanlar atlanır
        const ids = chosen.filter(id => !isInstalled(id));
        packages.start("depo-kur", ids.join(","), qsTr("Uygulamalar"), password.text);
    }

    function prepare() {
        if (!visible)
            return;
        background.capture();
        if (!installing && chosen.length === 0)
            chosen = offered.filter(app => app.firstRun === "secili").map(app => app.id);
    }

    onVisibleChanged: prepare()
    Component.onCompleted: prepare()

    // Arkadaki masaüstü tıklanmasın
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
        onWheel: wheel => wheel.accepted = true
    }

    LockBackground {
        id: background

        anchors.fill: parent
        source: root.backdrop
    }

    Rectangle {
        anchors.centerIn: parent
        width: 700
        height: body.implicitHeight + 64
        radius: 18
        color: Theme.color.surfaceWindow
        border.color: Theme.color.border

        ColumnLayout {
            id: body

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 32
            spacing: Theme.spacing.lg

            Label {
                text: !root.installing ? qsTr("Uygulamalarını seç")
                    : root.working ? qsTr("Uygulamalar kuruluyor")
                    : root.installedCount === root.chosen.length ? qsTr("Uygulamaların hazır")
                                                                 : qsTr("Bazı uygulamalar kurulamadı")
                font.pixelSize: Theme.font.title
                font.weight: Font.Bold
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 10
                rowSpacing: 10
                uniformCellWidths: true

                Repeater {
                    model: root.offered.filter(app => !root.installing || root.chosen.includes(app.id))

                    StoreCard {
                        required property var modelData

                        Layout.fillWidth: true
                        entry: modelData
                        packages: root.packages
                        selectable: !root.installing
                        selected: root.chosen.includes(modelData.id)
                        canInstall: false
                        onClicked: if (selectable) root.toggle(modelData.id)
                        onLaunchRequested: name => root.launchRequested(name)
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 10

                Label {
                    Layout.fillWidth: true
                    color: Theme.color.textSecondary
                    text: root.installing ? qsTr("%1/%2 kuruldu").arg(root.installedCount).arg(root.chosen.length)
                        : !root.online ? qsTr("İnternet bağlantısı yok")
                        : root.chosen.length === 0 ? qsTr("Uygulama seçilmedi")
                        : qsTr("%1 uygulama · %2 indirilecek").arg(root.chosen.length)
                            .arg(root.size(root.store?.downloadSize(root.chosen, !root.layerInstalled) ?? 0))
                }

                PushButton {
                    visible: !root.installing
                    primary: false
                    text: qsTr("Şimdi değil")
                    onClicked: root.done()
                }

                PushButton {
                    visible: !root.installing && !root.online
                    text: qsTr("Ağa bağlan")
                    onClicked: root.networkRequested()
                }

                PushButton {
                    visible: !root.installing && root.online
                    text: qsTr("Kur")
                    enabled: root.chosen.length > 0 && (root.packages?.available ?? false)
                    onClicked: passwordDialog.show()
                }

                PushButton {
                    visible: root.working
                    primary: false
                    text: qsTr("Arka planda sürdür")
                    onClicked: root.done()
                }

                PushButton {
                    visible: root.installing && !root.working && root.installedCount < root.chosen.length
                    primary: false
                    text: qsTr("Yeniden dene")
                    onClicked: passwordDialog.show()
                }

                PushButton {
                    visible: root.installing && !root.working
                    text: qsTr("Bitti")
                    onClicked: root.done()
                }
            }
        }
    }

    ModalDialog {
        id: passwordDialog

        property string message

        function show() {
            message = "";
            password.clear();
            open = true;
            password.focusInput();
        }

        title: qsTr("%1 uygulama kurulsun mu?").arg(root.chosen.length - root.installedCount)
        onOpenChanged: if (!open) password.clear()

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6

            Label {
                text: qsTr("Şifre")
                color: Theme.color.textSecondary
                font.pixelSize: Theme.font.small
            }

            InputField {
                id: password

                Layout.fillWidth: true
                password: true
                onAccepted: root.start()
            }
        }

        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: passwordDialog.message
            color: Theme.color.windowClose
            font.weight: Font.Medium
            wrapMode: Text.Wrap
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
                text: qsTr("Kur")
                enabled: password.text.length > 0 && !(root.packages?.pending ?? false)
                onClicked: root.start()
            }
        }
    }

    Connections {
        target: root.packages
        enabled: root.visible
        ignoreUnknownSignals: true

        function onStarted() {
            passwordDialog.open = false;
            root.installing = true;
        }

        function onRefused(message: string) {
            passwordDialog.message = message;
            password.clear();
            password.error = true;
            password.focusInput();
        }
    }
}
