// Duvar kağıdı: dikey bir renk geçişi üzerinde yumuşak renk lekeleri. Dört palet var (Ayarlar › Duvar
// kağıdı, renkleri WallpaperPalettes'te), her birinin açık ve koyu temada ayrı tonları vardır.
// Lekeler Figma'daki bulanıklaştırılmış elipslerin karşılığıdır. Bulanıklık efekti yerine radyal
// degrade kullanıldığı için çizimi ucuzdur. Konumlar 1440x900'lük tasarıma göre verilip ekrana
// ölçeklenir.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes

Rectangle {
    id: root

    // Paletin adı: "ankara-tasi", "bozkir", "kehribar", "gece". Varsayılan kullanıcının seçimi.
    property string name: Appearance.wallpaper
    readonly property var colors: WallpaperPalettes.colors(name, Theme.dark)
    readonly property real scaleFactor: width / 1440

    clip: true

    gradient: Gradient {
        GradientStop {
            position: 0
            color: root.colors.top

            Behavior on color {
                ColorAnimation { duration: Theme.motion.slow }
            }
        }
        GradientStop {
            position: 1
            color: root.colors.bottom

            Behavior on color {
                ColorAnimation { duration: Theme.motion.slow }
            }
        }
    }

    Repeater {
        model: root.colors.blobs

        Shape {
            id: blob

            required property var modelData

            // Figma'daki 180 px bulanıklık lekeyi her yönde büyütür, degrade bu yüzden daha
            // geniş bir alana yayılıyor.
            readonly property real diameter: (modelData[3] + 360) * root.scaleFactor
            readonly property color tint: modelData[0]

            x: (modelData[1] - 180) * root.scaleFactor
            y: (modelData[2] - 180) * root.scaleFactor
            width: diameter
            height: diameter

            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: blob.diameter / 2
                    centerY: blob.diameter / 2
                    centerRadius: blob.diameter / 2
                    focalX: centerX
                    focalY: centerY

                    GradientStop {
                        position: 0
                        color: Qt.alpha(blob.tint, blob.modelData[4])
                    }
                    GradientStop {
                        position: 0.45
                        color: Qt.alpha(blob.tint, blob.modelData[4] * 0.75)
                    }
                    GradientStop {
                        position: 1
                        color: Qt.alpha(blob.tint, 0)
                    }
                }

                PathRectangle {
                    width: blob.diameter
                    height: blob.diameter
                    radius: blob.diameter / 2
                }
            }
        }
    }
}
