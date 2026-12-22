// Duvar kağıdı paletleri. Wallpaper bunları çizer, Theme vurgu rengini bunlardan türetir (karar 0020).
pragma Singleton

import QtQuick

QtObject {
    // Her palet için açık ve koyu temada: üst ve alt renk, lekeler [renk, x, y, çap, opaklık]
    readonly property var palettes: ({
            "ankara-tasi": {
                light: { top: "#f4e3dc", bottom: "#e2c3b6", blobs: [
                        ["#d98b73", -160, 360, 760, 0.75], ["#f5d6b8", 760, -240, 760, 0.9],
                        ["#b9a3c9", 900, 420, 640, 0.55], ["#fff1e8", 120, -220, 560, 0.9]] },
                dark: { top: "#1c1412", bottom: "#2b1a16", blobs: [
                        ["#7a3a2c", -160, 420, 760, 0.9], ["#4a2a4a", 860, 400, 700, 0.75],
                        ["#3a2a22", 640, -260, 760, 0.9]] }
            },
            "bozkir": {
                light: { top: "#f3ead6", bottom: "#e2cfa8", blobs: [
                        ["#d4b06a", -160, 360, 760, 0.7], ["#f6e9c9", 760, -240, 760, 0.9],
                        ["#9fb08a", 900, 420, 640, 0.55], ["#fffaf0", 120, -220, 560, 0.9]] },
                dark: { top: "#17150f", bottom: "#2a2416", blobs: [
                        ["#6b5428", -160, 420, 760, 0.85], ["#3d4a30", 860, 400, 700, 0.7],
                        ["#3a3020", 640, -260, 760, 0.9]] }
            },
            "kehribar": {
                light: { top: "#fbe8cf", bottom: "#efb57e", blobs: [
                        ["#e8873e", -160, 360, 760, 0.7], ["#fde3b0", 760, -240, 760, 0.9],
                        ["#d9604a", 900, 420, 640, 0.5], ["#fff4e0", 120, -220, 560, 0.9]] },
                dark: { top: "#1d120a", bottom: "#3a1f10", blobs: [
                        ["#8a4a1e", -160, 420, 760, 0.9], ["#5a2a1a", 860, 400, 700, 0.75],
                        ["#40280f", 640, -260, 760, 0.9]] }
            },
            "gece": {
                light: { top: "#e3e6f2", bottom: "#b9bfdc", blobs: [
                        ["#7f8bc4", -160, 360, 760, 0.6], ["#dfe3f5", 760, -240, 760, 0.9],
                        ["#a58bc4", 900, 420, 640, 0.55], ["#f4f5fb", 120, -220, 560, 0.9]] },
                dark: { top: "#0f1220", bottom: "#1c1f36", blobs: [
                        ["#2d3466", -160, 420, 760, 0.9], ["#4a2d5c", 860, 400, 700, 0.75],
                        ["#1f2a4a", 640, -260, 760, 0.9]] }
            }
        })

    // Paletin geçerli temadaki renkleri (bilinmeyen ad Ankara Taşı sayılır)
    function colors(name: string, dark: bool): var {
        const set = palettes[name] ?? palettes["ankara-tasi"];
        return dark ? set.dark : set.light;
    }

    // Vurgu hesabı için renkler ve ekranda kapladıkları pay: [[renk, ağırlık], ...]. Renk geçişinin
    // iki ucu ekranın yarısını kaplar, lekeler çaplarının (bulanıklıkla büyümüş) karesi ve
    // opaklıklarıyla ağırlıklanır. Ölçüler Wallpaper'daki gibi 1440x900'lük tasarıma göre.
    function weightedColors(name: string, dark: bool): var {
        const set = colors(name, dark);
        const half = 1440 * 900 / 2;
        return [[set.top, half], [set.bottom, half]].concat(
            set.blobs.map(blob => [blob[0], blob[4] * Math.pow(blob[3] + 360, 2)]));
    }
}
