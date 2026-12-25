// Ayarlar › Güncelleme: güncellemenin aşaması, yenilikler, kendiliğinden indirme ve önceki sürüme dönme
// (docs/guncelleme.md). Figma: "Faz 7 · Güncelleme" sayfası.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.System
import Ankaros.UI

SettingsPage {
    id: root

    property var session: null

    readonly property string phase: Updates.state
    readonly property bool busy: ["checking", "downloading", "preparing"].includes(phase)
    // Kalan süre, indirmenin görülen başlangıcından beri olan hızdan bulunur
    property double startedAt: 0
    property double startedFrom: 0
    property string requestError

    readonly property string cardTitle: ({
            checking: qsTr("Denetleniyor"),
            current: qsTr("ankaros güncel"),
            available: qsTr("ankaros %1 çıktı"),
            downloading: qsTr("ankaros %1 iniyor"),
            preparing: qsTr("ankaros %1 hazırlanıyor"),
            ready: qsTr("ankaros %1 hazır"),
            failed: qsTr("ankaros %1 açılamadı"),
            offline: qsTr("Denetlenemedi"),
            error: qsTr("Güncellenemedi"),
            unsupported: "ankaros"
        }[phase] ?? "ankaros").replace("%1", Updates.nextVersion)

    readonly property string cardDetail: {
        switch (phase) {
        case "current":
            return Updates.checkedAt.getTime() > 0
                ? qsTr("Sürüm %1 · %2 denetlendi").arg(Updates.version).arg(dateText(Updates.checkedAt))
                : qsTr("Sürüm %1").arg(Updates.version);
        case "available":
            return qsTr("%1 MB · Şu an %2").arg(megabytes(Updates.total)).arg(Updates.version);
        case "downloading":
            return [qsTr("%1 / %2 MB").arg(megabytes(Updates.received)).arg(megabytes(Updates.total)), remaining()]
                .filter(text => text.length > 0).join(" · ");
        case "preparing":
            return qsTr("Çalışmaya devam edebilirsin");
        case "ready":
            return qsTr("Yeniden başlatınca açılır");
        case "failed":
            return qsTr("%1 geri geldi, dosyaların yerinde").arg(Updates.version);
        case "offline":
            return qsTr("Güncelleme sunucusuna ulaşılamadı");
        case "error":
            return Updates.error.charAt(0).toLocaleUpperCase(Qt.locale("tr_TR")) + Updates.error.slice(1);
        case "unsupported":
            return qsTr("Sürüm %1 · Diske kurulu değil").arg(Updates.version);
        }
        return Updates.version.length > 0 ? qsTr("Sürüm %1").arg(Updates.version) : "";
    }

    readonly property string cardAction: ({
            current: qsTr("Denetle"),
            available: qsTr("Güncelle"),
            downloading: qsTr("Durdur"),
            ready: qsTr("Yeniden başlat"),
            failed: qsTr("Yeniden dene"),
            offline: qsTr("Yeniden dene"),
            error: qsTr("Yeniden dene")
        })[phase] ?? ""

    function act() {
        requestError = "";
        switch (phase) {
        case "available":
        case "failed":
            Updates.download();
            break;
        case "downloading":
            Updates.cancel();
            break;
        case "ready":
            session?.reboot();
            break;
        default:
            Updates.check();
        }
    }

    function megabytes(bytes: double): int {
        return Math.round(bytes / 1000000);
    }

    function dateText(date: date): string {
        const time = Qt.formatTime(date, "HH:mm");
        const days = Math.round((new Date().setHours(0, 0, 0, 0) - new Date(date).setHours(0, 0, 0, 0)) / 86400000);
        return days === 0 ? qsTr("Bugün %1").arg(time) : days === 1 ? qsTr("Dün %1").arg(time)
                                                                    : date.toLocaleDateString(Qt.locale("tr_TR"), "d MMMM");
    }

    function remaining(): string {
        const seconds = (Date.now() - startedAt) / 1000;
        const speed = (Updates.received - startedFrom) / seconds;
        if (startedAt === 0 || seconds < 3 || !(speed > 0))
            return "";
        const minutes = (Updates.total - Updates.received) / speed / 60;
        return minutes < 1 ? qsTr("1 dakikadan az kaldı") : qsTr("%1 dakika kaldı").arg(Math.ceil(minutes));
    }

    function followDownload() {
        if (phase !== "downloading") {
            startedAt = 0;
        } else if (startedAt === 0) {
            startedAt = Date.now();
            startedFrom = Updates.received;
        }
    }

    title: qsTr("Güncelleme")
    onPhaseChanged: followDownload()
    Component.onCompleted: followDownload()

    Connections {
        target: Updates

        function onFailed(error: string) {
            root.requestError = error;
        }
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: Math.max(88, info.implicitHeight + 32)
        radius: 14
        color: Theme.color.surfaceHover

        RowLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 16

            Rectangle {
                implicitWidth: 56
                implicitHeight: 56
                radius: 14
                color: Theme.color.accent

                Icon {
                    anchors.centerIn: parent
                    name: "logo"
                    size: 30
                    color: Theme.color.textOnAccent
                }
            }

            ColumnLayout {
                id: info

                Layout.fillWidth: true
                spacing: progress.visible ? 8 : 5

                Label {
                    Layout.fillWidth: true
                    text: root.cardTitle
                    font.pixelSize: 18
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }

                Rectangle {
                    id: progress

                    Layout.fillWidth: true
                    visible: root.phase === "downloading" || root.phase === "preparing"
                    implicitHeight: 4
                    radius: 2
                    color: Theme.color.surfacePressed
                    clip: true

                    Rectangle {
                        // Hazırlanırken ne kadar kaldığı bilinmez, çubuk gidip gelir
                        readonly property bool moving: root.phase === "preparing"
                        property real position: 0

                        x: moving ? position * (progress.width - width) : 0
                        width: moving ? progress.width * 0.3
                                      : progress.width * Math.min(1, Updates.received / Math.max(1, Updates.total))
                        height: parent.height
                        radius: 2
                        color: Theme.color.accent

                        SequentialAnimation on position {
                            running: progress.visible && root.phase === "preparing"
                            loops: Animation.Infinite

                            NumberAnimation {
                                to: 1
                                duration: 1100
                                easing.type: Easing.InOutQuad
                            }

                            NumberAnimation {
                                to: 0
                                duration: 1100
                                easing.type: Easing.InOutQuad
                            }
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    text: root.requestError.length > 0 ? root.requestError : root.cardDetail
                    textFormat: Text.PlainText
                    color: Theme.color.textSecondary
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                }
            }

            PushButton {
                visible: root.cardAction.length > 0
                primary: root.phase === "available" || root.phase === "ready"
                text: root.cardAction
                onClicked: root.act()
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        visible: Updates.notes.length > 0 && root.phase !== "unsupported"
        implicitHeight: notes.implicitHeight + 28
        radius: 12
        color: Theme.color.surfaceHover

        ColumnLayout {
            id: notes

            x: 14
            y: 14
            width: parent.width - 28
            spacing: 9

            Label {
                text: qsTr("Yenilikler")
                font.weight: Font.DemiBold
            }

            Repeater {
                model: Updates.notes

                RowLayout {
                    id: note

                    required property string modelData

                    spacing: 10

                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: 6
                        implicitWidth: 5
                        implicitHeight: 5
                        radius: 2.5
                        color: Theme.color.accent
                    }

                    Label {
                        Layout.fillWidth: true
                        text: note.modelData
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        visible: root.phase.length > 0 && root.phase !== "unsupported"
        implicitHeight: options.implicitHeight + 8
        radius: 12
        color: Theme.color.surfaceHover

        ColumnLayout {
            id: options

            x: 14
            y: 4
            width: parent.width - 26
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 50

                SettingLabel {
                    Layout.fillWidth: true
                    text: qsTr("Kendiliğinden indir")
                    font.weight: Font.Normal
                    info: qsTr("Yeni sürüm arka planda iner. Sen yeniden başlatmadan açılmaz.")
                }

                ToggleSwitch {
                    checked: Updates.automatic
                    onToggled: checked => Updates.setAutomatic(checked)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 50
                visible: Updates.previousVersion.length > 0
                spacing: 10

                SettingLabel {
                    Layout.fillWidth: true
                    text: qsTr("Önceki sürüm")
                    font.weight: Font.Normal
                    info: qsTr("Yeni sürümde sorun olursa eskisine dönebilirsin. Dosyaların ve uygulamaların kalır.")
                }

                Label {
                    text: Updates.previousVersion
                    color: Theme.color.textSecondary
                    font.weight: Font.Medium
                }

                PushButton {
                    primary: false
                    enabled: !root.busy
                    text: qsTr("Geri dön")
                    onClicked: {
                        root.requestError = "";
                        Updates.goBack();
                    }
                }
            }
        }
    }
}
