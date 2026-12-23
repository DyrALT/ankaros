// Keşfet: seçilmiş uygulamalar, Debian deposunda arama ve uygulama sayfası (Figma: "Faz 7 · Mağaza").
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.System
import Ankaros.UI

Item {
    id: root

    property string category
    // Açık uygulama sayfası, yoksa null
    property var current: null
    readonly property bool busy: Packages.job.kind !== undefined || Packages.pending
    readonly property bool canInstall: Packages.available && !busy
    readonly property string query: search.text.trim()
    readonly property bool searching: query.length > 0
    readonly property var visibleApps: StoreCatalog.apps.filter(app => searching
        ? [app.name, app.kind, app.description, app.package].some(text => root.fold(text).includes(root.fold(root.query)))
        : root.category.length === 0 || app.category === root.category)
    readonly property bool layerInstalled: Packages.layers.some(layer => layer.id === "debian" && layer.installed)

    // Katmanların durumu servisten sonradan gelir, ilk uygulama kurulunca da depo aranabilir olur
    onLayerInstalledChanged: if (searching) searchDelay.restart()

    signal installRequested(entry: var)
    signal removeRequested(app: var)

    // Büyük/küçük harf ve noktalı/noktasız i farkı aramayı etkilemesin
    function fold(text: string): string {
        return text.toLocaleLowerCase(Qt.locale("tr_TR")).replace(/ı/g, "i");
    }

    function show(entry: var) {
        current = entry;
        StoreCatalog.loadDetails(entry);
    }

    // Önizleme için (--search)
    function find(text: string) {
        search.text = text;
    }

    component Section: Label {
        Layout.fillWidth: true
        Layout.topMargin: Theme.spacing.sm
        color: Theme.color.textSecondary
        font.pixelSize: Theme.font.small
        font.weight: Font.DemiBold
    }

    component Cards: GridLayout {
        id: cards

        property alias model: repeater.model

        visible: repeater.count > 0
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 10
        rowSpacing: 10
        uniformCellWidths: true

        Repeater {
            id: repeater

            StoreCard {
                required property var modelData

                Layout.fillWidth: true
                entry: modelData
                packages: Packages
                installEnabled: root.canInstall
                onClicked: root.show(modelData)
                onInstallRequested: root.installRequested(modelData)
                onLaunchRequested: name => Packages.launch(AppCatalog.command(name))
            }
        }

        // Tek kart da yarım genişlikte kalsın
        Item {
            visible: repeater.count === 1
            Layout.fillWidth: true
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 32
        anchors.rightMargin: 32
        anchors.topMargin: Theme.spacing.xl
        visible: root.current === null
        spacing: Theme.spacing.lg

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 36

            Label {
                Layout.fillWidth: true
                text: qsTr("Keşfet")
                font.pixelSize: Theme.font.title
                font.weight: Font.Bold
            }

            InputField {
                id: search

                Layout.preferredWidth: 180
                placeholder: qsTr("Ara")
                onTextChanged: searchDelay.restart()
            }
        }

        Row {
            visible: !root.searching
            spacing: 8

            Repeater {
                model: [
                    { id: "", label: qsTr("Tümü") },
                    { id: "İnternet", label: qsTr("İnternet") },
                    { id: "Ofis", label: qsTr("Ofis") },
                    { id: "Medya", label: qsTr("Medya") },
                    { id: "Araçlar", label: qsTr("Araçlar") }
                ]

                ChoiceChip {
                    required property var modelData

                    text: modelData.label
                    selected: root.category === modelData.id
                    onClicked: root.category = modelData.id
                }
            }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentHeight: content.implicitHeight + Theme.spacing.xl
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: content

                width: parent.width
                spacing: 10

                Cards {
                    model: root.visibleApps
                }

                Section {
                    visible: repoCards.visible
                    text: qsTr("Debian deposu")
                }

                Cards {
                    id: repoCards

                    model: root.searching ? StoreCatalog.results : []
                }

                Section {
                    visible: root.searching && text.length > 0
                    horizontalAlignment: Text.AlignHCenter
                    text: StoreCatalog.searching || searchDelay.running ? qsTr("Aranıyor…")
                        : !root.layerInstalled ? qsTr("Depoda arama, ilk uygulama kurulunca açılır")
                        : root.visibleApps.length + StoreCatalog.results.length === 0 ? qsTr("Sonuç yok") : ""
                }
            }
        }
    }

    // Her harfte ayrı arama başlamasın
    Timer {
        id: searchDelay

        interval: 350
        onTriggered: StoreCatalog.search(root.layerInstalled ? root.query : "")
    }

    AppPage {
        anchors.fill: parent
        visible: root.current !== null
        entry: root.current ?? ({})
        canInstall: root.canInstall
        onBackRequested: root.current = null
        onInstallRequested: root.installRequested(root.current)
        onRemoveRequested: app => root.removeRequested(app)
    }
}
