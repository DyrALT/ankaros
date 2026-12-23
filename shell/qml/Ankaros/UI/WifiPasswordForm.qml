// Wi-Fi şifresi (Figma: "Wi-Fi şifresi"). Yanlış şifrede açık kalır. hidden ise ağın adı da sorulur
// ("Diğer ağ…"). Ayarlar'da iletişim penceresinin, hızlı ayarlarda panelin içindedir.
import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root

    property var network: null
    property string networkId
    property bool hidden: false
    property bool busy: false
    property string message

    signal finished

    function start(id, error) {
        root.networkId = id;
        root.message = error;
        root.busy = false;
        nameField.clear();
        passwordField.clear();
        (root.hidden ? nameField : passwordField).focusInput();
    }

    function submit() {
        if (root.busy || !connectButton.enabled)
            return;
        root.message = "";
        if (root.hidden)
            root.networkId = root.network.wifiIdOf(nameField.text);
        root.busy = true;
        root.network.connectWifi(root.networkId, passwordField.text);
    }

    spacing: 8

    component FieldLabel: Label {
        color: Theme.color.textSecondary
        font.pixelSize: Theme.font.small
        font.weight: Font.Medium
    }

    FieldLabel {
        visible: root.hidden
        text: qsTr("Ağ adı")
    }

    InputField {
        id: nameField

        Layout.fillWidth: true
        Layout.bottomMargin: 4
        visible: root.hidden
        enabled: !root.busy
        onAccepted: passwordField.focusInput()
    }

    FieldLabel {
        text: qsTr("Şifre")
    }

    InputField {
        id: passwordField

        Layout.fillWidth: true
        password: true
        enabled: !root.busy
        onAccepted: root.submit()
    }

    Label {
        Layout.fillWidth: true
        visible: root.message.length > 0
        text: root.message
        color: Theme.color.windowClose
        font.pixelSize: Theme.font.small
        font.weight: Font.Medium
        wrapMode: Text.WordWrap
    }

    RowLayout {
        Layout.alignment: Qt.AlignRight
        Layout.topMargin: 8
        spacing: 10

        PushButton {
            primary: false
            text: qsTr("Vazgeç")
            onClicked: root.finished()
        }

        PushButton {
            id: connectButton

            enabled: !root.busy && (root.hidden ? nameField.text.length > 0 : passwordField.text.length > 0)
            text: root.busy ? qsTr("Bağlanıyor…") : qsTr("Bağlan")
            onClicked: root.submit()
        }
    }

    Connections {
        target: root.network
        ignoreUnknownSignals: true

        function onWifiConnectFinished(id: string, error: string) {
            if (!root.busy || id !== root.networkId)
                return;
            root.busy = false;
            if (error.length === 0) {
                passwordField.clear();
                root.finished();
                return;
            }
            root.message = error;
            passwordField.focusInput();
            passwordField.error = true;
        }
    }
}
