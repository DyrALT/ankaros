// Mac önizlemesi için sahte güncelleme (Ankaros.System). ankaros'ta bunun yerine C++ Updates sınıfı
// (updates.cpp) güncelleme servisiyle konuşur. --update DURUM ile başka bir durum görünür
// (available, downloading, preparing, ready, failed, offline, error, unsupported, updated).
pragma Singleton

import QtQuick

QtObject {
    id: root

    readonly property string argument: {
        const list = Qt.application.arguments;
        const index = list.indexOf("--update");
        return index >= 0 ? list[index + 1] : "current";
    }
    property string state: argument === "updated" ? "current" : argument
    property string version: "0.7.0"
    readonly property string nextVersion: ["available", "downloading", "preparing", "ready", "failed"].includes(state)
        ? "0.8.0" : ""
    property string previousVersion: "0.6.0"
    property string updatedVersion: argument === "updated" ? "0.7.0" : ""
    property double received: 54000000
    readonly property double total: 137000000
    property date checkedAt: new Date()
    property bool automatic: true
    readonly property string error: state === "error" ? "Güncellemenin imzası geçersiz" : ""
    readonly property list<string> notes: ["Ses: hoparlör ve kulaklık seçimi", "Dosyalar’da sekmeler",
        "Wi-Fi uykudan sonra daha çabuk bağlanıyor"]

    signal changed
    signal failed(error: string)

    readonly property Timer timer: Timer {
        interval: 250
        repeat: true
        running: root.state === "downloading" && root.argument !== "downloading"
        onTriggered: {
            root.received = Math.min(root.total, root.received + root.total / 20);
            if (root.received === root.total)
                root.state = "ready";
        }
    }

    function check() {
        state = "available";
    }

    function download() {
        received = 0;
        state = "downloading";
    }

    function cancel() {
        state = "available";
    }

    function goBack() {
        state = "ready";
    }

    function setAutomatic(value: bool) {
        automatic = value;
    }

    function acknowledge() {
        updatedVersion = "";
    }
}
