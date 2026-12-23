// Mac önizlemesi için sahte paket listesi (Ankaros.System). ankaros'ta bunun yerine C++ Packages sınıfı
// (packages.cpp) paket servisiyle (ankaros-apps) konuşur. Şifre "ankaros"tur, kurulum birkaç saniyede
// biter, "zoom" paketi bilerek başarısız olur.
pragma Singleton

import QtQuick

QtObject {
    id: root

    readonly property bool available: true
    property var apps: [
        { package: "code", name: "Visual Studio Code", layer: "Debian 13", layerId: "debian", version: "1.151.1", size: 421888, launchable: true },
        { package: "gimp", name: "GIMP", layer: "Debian 13", layerId: "debian", version: "3.0.4", size: 141312, launchable: true },
        { package: "ripgrep", name: "ripgrep", layer: "Debian 13", layerId: "debian", version: "14.1.1", size: 5120, launchable: false },
        { package: "gimp", name: "GIMP", layer: "Fedora 45", layerId: "fedora", version: "3.0.6-2", size: 150112, launchable: true },
        { package: "defter.appimage", name: "Defter", layer: "Debian 13", layerId: "debian", version: "0.8", size: 92160, launchable: true }
    ]
    property var layers: [
        { id: "debian", title: "Debian 13", installed: true, count: 4, size: 1363148 },
        { id: "fedora", title: "Fedora 45", installed: false, count: 0, size: 0 },
        { id: "windows", title: "Windows", installed: false, count: 0, size: 0 }
    ]
    property var job: ({})
    property var failure: ({})
    property bool pending: false

    property var request: null

    signal started
    signal refused(string message)

    readonly property Timer timer: Timer {
        interval: 400
        repeat: true
        onTriggered: root.tick()
    }

    function files() {
        return [
            { path: "/home/ankaros/İndirilenler/obsidian_1.9.2_arm64.deb", name: "obsidian_1.9.2_arm64.deb", folder: "İndirilenler", size: 100352 },
            { path: "/home/ankaros/İndirilenler/zoom_arm64.deb", name: "zoom_arm64.deb", folder: "İndirilenler", size: 188416 },
            { path: "/home/ankaros/İndirilenler/kalem-2.4-1.aarch64.rpm", name: "kalem-2.4-1.aarch64.rpm", folder: "İndirilenler", size: 40960 },
            { path: "/home/ankaros/İndirilenler/Cetvel-3.1-arm64.AppImage", name: "Cetvel-3.1-arm64.AppImage", folder: "İndirilenler", size: 81920 },
            { path: "/home/ankaros/İndirilenler/7z2606-x64.exe", name: "7z2606-x64.exe", folder: "İndirilenler", size: 1621 },
            { path: "/home/ankaros/eski_amd64.deb", name: "eski_amd64.deb", folder: "Ev klasörü", size: 2048 }
        ];
    }

    function info(path) {
        const name = path.split("/").pop().split(/_|-\d/)[0];
        const appImage = path.endsWith(".AppImage");
        return {
            package: name,
            version: appImage ? "3.1" : "1.9.2",
            maintainer: appImage ? "" : "Örnek Yayıncı",
            size: appImage ? 81920 : 312000,
            layer: path.endsWith(".rpm") ? "fedora" : "debian",
            error: name === "eski" ? qsTr("Bu paket amd64 işlemciler için, bu bilgisayar arm64") : ""
        };
    }

    function start(kind, target, title, password) {
        if (password !== "ankaros") {
            refused(qsTr("Şifre yanlış"));
            return;
        }
        clearFailure();
        request = { kind: kind, target: target, title: title };
        const [first, ...rest] = target.split(",");
        job = { kind: kind, name: kind === "kur" ? title : kind === "depo-kur" ? first : target, remaining: rest, stage: qsTr("İndiriliyor"), percent: 0, step: 1, total: 2, stoppable: true };
        started();
        timer.start();
    }

    function tick() {
        const next = Object.assign({}, job);
        next.percent += 20;
        if (next.percent > 100) {
            if (next.step === 2 && next.kind === "depo-kur") {
                const entry = StoreCatalog.entry(next.name);
                const name = entry.name ?? next.name;
                apps = apps.concat([{ package: entry.package ?? next.name, name: name, layer: "Debian 13",
                                      layerId: "debian", version: "1.0", size: 1024 * (entry.disk ?? 40),
                                      launchable: true }]);
                if (next.remaining.length > 0) {
                    job = { kind: "depo-kur", name: next.remaining[0], remaining: next.remaining.slice(1),
                            stage: qsTr("İndiriliyor"), percent: 0, step: 1, total: 2, stoppable: true };
                    return;
                }
            }
            if (next.step === 2 || request.title === "zoom") {
                finish();
                return;
            }
            next.percent = 0;
            next.step = 2;
            next.stage = qsTr("Kuruluyor");
            next.stoppable = false;
        }
        job = next;
    }

    function finish() {
        stop();
        if (request.title === "zoom")
            failure = Object.assign({ message: qsTr("Paket kurulamadı (ayrıntı: /var/log/ankaros-apps.log)") }, request);
        else if (request.kind === "kaldir")
            apps = apps.filter(app => app.layerId + "/" + app.package !== request.target);
        else if (request.kind === "kur")
            addApp();
    }

    function addApp() {
        const layer = layers.find(item => item.id === info(request.target).layer);
        apps = apps.concat([{ package: request.title, name: request.title, layer: layer.title, layerId: layer.id,
                              version: "1.9.2", size: 312000, launchable: false }]);
    }

    function stop() {
        timer.stop();
        job = {};
    }

    function clearFailure() {
        failure = {};
    }

    function isWindowsFile(path) {
        return /\.(exe|msi)$/i.test(path);
    }

    function openWindowsFile(path) {
        console.log("Windows programı açılıyor:", path);
    }

    function removeWindowsApps() {
        console.log("Windows programlarını kaldırma penceresi");
    }

    function launch(command) {
        console.log("açılıyor:", command);
    }
}
