// Mac önizlemesi için sahte USB bellek (Ankaros.System). ankaros'ta bunun yerine C++ Disks sınıfı
// (disks.cpp) disk servisiyle (ankaros-disks) konuşur. --usb ile bir bellek takılı görünür.
pragma Singleton

import QtQuick

QtObject {
    id: root

    property var volumes: Qt.application.arguments.includes("--usb")
        ? [{ id: "sda1", name: "KINGSTON", state: "unmounted", path: "" }] : []

    signal mountFinished(id: string, error: string)
    signal ejectFinished(id: string, error: string)

    readonly property Timer timer: Timer {
        interval: 1500
        onTriggered: {
            root.change("ejected", "");
            root.volumes = [];
            root.ejectFinished("sda1", "");
        }
    }

    function change(state: string, path: string) {
        volumes = volumes.map(volume => Object.assign({}, volume, { state: state, path: path }));
    }

    function mount(id: string) {
        change("mounted", "/tmp");
        mountFinished(id, "");
    }

    function eject(id: string) {
        change("ejecting", "/tmp");
        timer.start();
    }
}
