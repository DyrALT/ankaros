// Uygulamalar: kurulu paketler, süren kurulum ve başarısız olan son iş.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.System
import Ankaros.UI
import "Format.js" as Format

Item {
    id: root

    signal installRequested
    signal removeRequested(app: var)
    signal retryRequested(failure: var)
    signal detailsRequested(failure: var)

    readonly property var job: Packages.job
    readonly property bool busy: job.kind !== undefined || Packages.pending
    // Katman işleri Katmanlar sayfasında görünür
    readonly property bool installing: job.kind === "kur" || job.kind === "depo-kur"
    readonly property string jobName: job.kind === "depo-kur" ? StoreCatalog.nameFor(job.name) : job.name ?? ""
    readonly property var failure: Packages.failure
    readonly property bool failed: failure.kind === "kur" || failure.kind === "depo-kur" || failure.kind === "kaldir"
    // Paketler ve kullanıcının Windows programları (docs/windows.md)
    readonly property var allApps: Packages.apps.concat(AppCatalog.windowsApps.map(name => ({
        package: name.toLowerCase(), name: name, layer: "Windows", layerId: "windows",
        version: "", size: 0, launchable: true
    })))
    readonly property bool empty: allApps.length === 0 && !installing && !failed
    readonly property var visibleApps: {
        const query = search.text.trim().toLocaleLowerCase();
        return root.allApps.filter(app => query.length === 0
            || app.name.toLocaleLowerCase().includes(query) || app.package.includes(query));
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 32
        anchors.rightMargin: 32
        anchors.topMargin: Theme.spacing.xl
        spacing: Theme.spacing.lg

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            spacing: 10

            Label {
                Layout.fillWidth: true
                text: qsTr("Uygulamalar")
                font.pixelSize: Theme.font.title
                font.weight: Font.Bold
            }

            InputField {
                id: search

                visible: !root.empty
                Layout.preferredWidth: 180
                placeholder: qsTr("Ara")
            }

            PushButton {
                visible: !root.empty
                text: qsTr("Dosyadan kur")
                enabled: Packages.available && !root.busy
                onClicked: root.installRequested()
            }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root.empty
            clip: true
            contentHeight: rows.implicitHeight + Theme.spacing.xl
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: rows

                width: parent.width
                spacing: 10

                ListRow {
                    Layout.fillWidth: true
                    visible: root.installing
                    title: root.jobName
                    subtitle: root.job.stage ?? ""
                    progress: root.installing ? root.job.percent : -2
                    progressLabel: root.installing
                        ? Format.join([root.job.percent >= 0 ? "%" + root.job.percent : "",
                                       Format.step(root.job)]) : ""
                    icon: AppIcon {
                        size: 48
                        app: root.jobName
                    }

                    PushButton {
                        primary: false
                        text: qsTr("Durdur")
                        enabled: root.job.stoppable ?? false
                        onClicked: Packages.stop()
                    }
                }

                ListRow {
                    Layout.fillWidth: true
                    visible: root.failed
                    title: root.failure.title ?? ""
                    subtitle: Format.shortError(root.failure.message)
                    icon: AppIcon {
                        size: 48
                        app: root.failure.title ?? ""
                    }

                    PushButton {
                        primary: false
                        text: qsTr("Ayrıntılar")
                        onClicked: root.detailsRequested(root.failure)
                    }

                    PushButton {
                        text: qsTr("Yeniden dene")
                        enabled: !root.busy
                        onClicked: root.retryRequested(root.failure)
                    }
                }

                Repeater {
                    model: root.visibleApps

                    ListRow {
                        id: row

                        required property var modelData
                        readonly property bool removing: root.job.kind === "kaldir"
                                                         && root.job.name === modelData.layerId + "/" + modelData.package
                        readonly property string command: AppCatalog.command(modelData.name)

                        Layout.fillWidth: true
                        title: modelData.name
                        subtitle: removing ? root.job.stage
                                           : Format.join([Format.version(modelData.version), modelData.layer,
                                                          Format.size(modelData.size)])
                        progress: removing ? root.job.percent : -2
                        progressLabel: removing && root.job.percent >= 0 ? "%" + root.job.percent : ""
                        icon: AppIcon {
                            size: 48
                            app: row.modelData.name
                        }

                        PushButton {
                            visible: !row.removing
                            primary: false
                            text: qsTr("Kaldır")
                            enabled: !root.busy
                            onClicked: {
                                if (row.modelData.layerId === "windows")
                                    Packages.removeWindowsApps();
                                else
                                    root.removeRequested(row.modelData);
                            }
                        }

                        PushButton {
                            visible: !row.removing && row.modelData.launchable
                            text: qsTr("Aç")
                            onClicked: Packages.launch(AppCatalog.command(row.modelData.name))
                        }
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.empty

            ColumnLayout {
                anchors.centerIn: parent
                spacing: Theme.spacing.lg

                AppIcon {
                    Layout.alignment: Qt.AlignHCenter
                    size: 72
                    app: "Paket Merkezi"
                }

                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: Packages.available ? qsTr("Henüz uygulama yok") : qsTr("Paket servisine ulaşılamıyor")
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }

                PushButton {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Dosyadan kur")
                    enabled: Packages.available && !root.busy
                    onClicked: root.installRequested()
                }
            }
        }
    }
}
