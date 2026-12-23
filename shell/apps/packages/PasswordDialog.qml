// Onay ve şifre: kurma, kaldırma ve katman işleri. İş başlayınca kapanır, şifre yanlışsa açık kalır.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.System
import Ankaros.UI
import "Format.js" as Format

ModalDialog {
    id: root

    property string kind
    property string target
    property string name
    property string acceptText
    // Kurulumda paketin bilgileri: { package, version, maintainer, size, layer, error }
    property var details: null
    property string note
    property string message

    readonly property bool blocked: (details?.error ?? "").length > 0
    // Paketin kurulacağı katman
    readonly property var packageLayer: Packages.layers.find(item => item.id === details?.layer) ?? null

    function begin(newKind: string, newTarget: string, newName: string) {
        kind = newKind;
        target = newTarget;
        name = newName;
        message = "";
        password.clear();
        open = true;
        password.focusInput();
    }

    function install(path: string) {
        details = Packages.info(path);
        title = "";
        note = "";
        acceptText = qsTr("Kur");
        begin("kur", path, details.package);
    }

    // Mağazadan: katalogdaki uygulama ya da depodaki paket
    function installFromStore(entry: var) {
        const found = StoreCatalog.details.package === entry.package ? StoreCatalog.details : {};
        details = { package: entry.name, maintainer: entry.publisher ?? "", version: found.version ?? "",
                    size: 1024 * (found.disk ?? entry.disk ?? 0), layer: "debian", error: "" };
        title = "";
        note = "";
        acceptText = qsTr("Kur");
        begin("depo-kur", entry.id, entry.name);
    }

    function remove(app: var) {
        details = null;
        title = qsTr("%1 kaldırılsın mı?").arg(app.name);
        note = "";
        acceptText = qsTr("Kaldır");
        begin("kaldir", app.layerId + "/" + app.package, app.name);
    }

    function layerAction(newKind: string, newLayer: var) {
        details = null;
        note = "";
        if (newKind === "katman-sil") {
            title = qsTr("%1 silinsin mi?").arg(newLayer.title);
            note = newLayer.count > 0 ? qsTr("İçindeki %1 uygulama da silinir.").arg(newLayer.count) : "";
            acceptText = qsTr("Sil");
        } else if (newKind === "katman-kur") {
            title = qsTr("%1 kurulsun mu?").arg(newLayer.title);
            if (newLayer.id === "windows")
                note = qsTr("Windows programları için gerekli, yaklaşık %1 yer kaplar.").arg(Format.layerSize("windows"));
            acceptText = qsTr("Kur");
        } else {
            title = qsTr("%1 güncellensin mi?").arg(newLayer.title);
            acceptText = qsTr("Güncelle");
        }
        begin(newKind, newLayer.id, newLayer.title);
    }

    // Başarısız işi yeniden dener
    function retry(failure: var) {
        if (failure.kind === "kur") {
            install(failure.target);
        } else if (failure.kind === "depo-kur") {
            details = null;
            title = qsTr("%1 kurulsun mu?").arg(failure.title);
            note = "";
            acceptText = qsTr("Kur");
            begin("depo-kur", failure.target, failure.title);
        } else {
            const [layerId, name] = failure.target.split("/");
            remove({ layerId: layerId, package: name, name: failure.title });
        }
    }

    function accept() {
        if (blocked || Packages.pending || password.text.length === 0)
            return;
        message = "";
        Packages.start(kind, target, name, password.text);
    }

    component InfoRow: RowLayout {
        property alias label: rowLabel.text
        property alias info: rowLabel.info
        property alias value: rowValue.text

        Layout.fillWidth: true
        visible: value.length > 0

        SettingLabel {
            id: rowLabel

            Layout.fillWidth: true
        }

        Label {
            id: rowValue

            font.weight: Font.Medium
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.details !== null
        spacing: 14

        AppIcon {
            size: 52
            app: root.name
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3

            Label {
                Layout.fillWidth: true
                text: root.name
                font.pixelSize: 17
                font.weight: Font.Bold
                elide: Text.ElideRight
            }

            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: root.details?.maintainer ?? ""
                color: Theme.color.textSecondary
                font.pixelSize: Theme.font.small
                elide: Text.ElideRight
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        visible: root.details !== null
        spacing: 10

        InfoRow {
            label: qsTr("Sürüm")
            value: Format.version(root.details?.version)
        }

        InfoRow {
            label: qsTr("Boyut")
            value: Format.size(root.details?.size ?? 0)
        }

        InfoRow {
            label: qsTr("Katman")
            info: qsTr("Uygulama bu dağıtımın dosyalarıyla çalışır. Kurulu değilse önce o indirilir.")
            value: !root.packageLayer ? "" : root.packageLayer.installed ? root.packageLayer.title
                                                           : qsTr("%1, kurulacak (%2)")
                                                                 .arg(root.packageLayer.title)
                                                                 .arg(Format.layerSize(root.packageLayer.id))
        }
    }

    Label {
        Layout.fillWidth: true
        visible: root.note.length > 0
        text: root.note
        wrapMode: Text.Wrap
    }

    ColumnLayout {
        Layout.fillWidth: true
        visible: !root.blocked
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
            onAccepted: root.accept()
        }
    }

    Label {
        Layout.fillWidth: true
        visible: text.length > 0
        text: root.blocked ? root.details.error : root.message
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
            onClicked: root.open = false
        }

        PushButton {
            visible: !root.blocked
            text: root.acceptText
            enabled: password.text.length > 0 && !Packages.pending
            onClicked: root.accept()
        }
    }

    onOpenChanged: if (!open) password.clear()

    Connections {
        target: Packages

        function onStarted() {
            root.open = false;
        }

        function onRefused(message: string) {
            root.message = message;
            password.clear();
            password.error = true;
            password.focusInput();
        }
    }
}
