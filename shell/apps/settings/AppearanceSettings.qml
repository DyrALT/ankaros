// Ayarlar › Görünüm: tema, pencere düğmelerinin konumu ve stili. Seçimler Appearance'a yazılır,
// açık pencerelere hemen uygulanır. Figma: "B · Pencereler ve Ayarlar" sayfası.
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.UI

SettingsPage {
    id: root

    title: qsTr("Görünüm")

    // Tema kartının küçük önizlemesi: duvar kağıdı, bir pencere ve alt çubuk
    component ThemePreview: Rectangle {
        id: themePreview

        property bool dark

        width: 168
        height: 96
        radius: 8
        clip: true
        gradient: Gradient {
            GradientStop {
                position: 0
                color: themePreview.dark ? "#2b1a16" : "#f4e3dc"
            }
            GradientStop {
                position: 1
                color: themePreview.dark ? "#4a2a2a" : "#d99a84"
            }
        }

        Rectangle {
            x: 36
            y: 12
            width: 96
            height: 52
            radius: 4
            color: themePreview.dark ? "#201e1d" : "#fbfaf8"
        }

        Rectangle {
            x: 8
            y: 78
            width: 152
            height: 12
            radius: 4
            color: themePreview.dark ? Qt.rgba(0.118, 0.110, 0.106, 0.75) : Qt.rgba(1, 1, 1, 0.75)

            Rectangle {
                x: 3
                y: 2
                width: 8
                height: 8
                radius: 2
                color: Theme.color.accent
            }
        }
    }

    ColumnLayout {
        spacing: 10

        SectionTitle {
            text: qsTr("Tema")
        }

        Row {
            spacing: Theme.spacing.md

            OptionCard {
                label: qsTr("Açık")
                // Kartlar o an geçerli temayı gösterir (önizlemenin --dark seçeneği ayarı değiştirmez)
                selected: !Theme.dark
                onChosen: {
                    Appearance.darkMode = false;
                    Theme.dark = Qt.binding(() => Appearance.darkMode);
                }

                ThemePreview {
                    dark: false
                }
            }

            OptionCard {
                label: qsTr("Koyu")
                selected: Theme.dark
                onChosen: {
                    Appearance.darkMode = true;
                    Theme.dark = Qt.binding(() => Appearance.darkMode);
                }

                ThemePreview {
                    dark: true
                }
            }
        }
    }

    ColumnLayout {
        spacing: 10

        SectionTitle {
            text: qsTr("Vurgu rengi")
        }

        SettingLabel {
            text: qsTr("Renk")
            info: qsTr("Başlat düğmesinde, seçili öğelerde, odaklanan alanlarda ve Terminal isteminde kullanılan renk. \"Duvar kağıdından\" seçiliyse duvar kağıdı ya da tema değişince kendiliğinden uyar. Renk okunur kalsın diye gerekirse biraz açılır ya da koyulaştırılır.")
        }

        Row {
            id: swatches

            // Fare üstündeki rengin adı, yoksa seçili olanınki (satırın altında yazar)
            property string hoveredLabel
            property string selectedLabel

            spacing: Theme.spacing.sm

            Repeater {
                // value boşsa duvar kağıdından
                model: [{ value: "", label: qsTr("Duvar kağıdından") },
                    { value: "#c0674e", label: qsTr("Ankara Taşı") },
                    { value: "#c98a2b", label: qsTr("Kehribar") },
                    { value: "#7f8a3c", label: qsTr("Zeytin") },
                    { value: "#3f8a68", label: qsTr("Çam") },
                    { value: "#2f7fae", label: qsTr("Deniz") },
                    { value: "#5b62c4", label: qsTr("Çivit") },
                    { value: "#9a52a0", label: qsTr("Mor") },
                    { value: "#c4506f", label: qsTr("Gül") }]

                Item {
                    id: swatch

                    required property var modelData

                    readonly property bool fromWallpaper: modelData.value === ""
                    readonly property bool selected: fromWallpaper
                        ? Appearance.accentMode === "wallpaper"
                        : Appearance.accentMode === "custom" && Appearance.accentColor === modelData.value
                    // Rengin bu temada gerçekte görüneceği hali (Theme de aynı düzeltmeyi yapar)
                    readonly property color shown: fromWallpaper
                        ? Theme.color.wallpaperAccent
                        : Accent.legible(modelData.value, Theme.color.surfaceWindow)

                    width: 36
                    height: 36

                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData.label
                    Accessible.checked: selected

                    // Seçili rengin çevresindeki halka
                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: "transparent"
                        border.width: 2
                        border.color: swatch.selected ? Theme.color.textPrimary
                                                      : hover.hovered ? Theme.color.border : "transparent"
                    }

                    Rectangle {
                        anchors.centerIn: parent
                        width: 26
                        height: 26
                        radius: 13
                        color: swatch.shown

                        Behavior on color {
                            ColorAnimation { duration: Theme.motion.normal }
                        }

                        Icon {
                            anchors.centerIn: parent
                            visible: swatch.fromWallpaper
                            name: "image"
                            size: 14
                            color: Accent.textOn(swatch.shown)
                        }
                    }

                    onSelectedChanged: if (selected) swatches.selectedLabel = modelData.label
                    Component.onCompleted: if (selected) swatches.selectedLabel = modelData.label

                    HoverHandler {
                        id: hover

                        onHoveredChanged: {
                            if (hovered)
                                swatches.hoveredLabel = swatch.modelData.label;
                            else if (swatches.hoveredLabel === swatch.modelData.label)
                                swatches.hoveredLabel = "";
                        }
                    }

                    TapHandler {
                        onTapped: {
                            if (swatch.fromWallpaper) {
                                Appearance.accentMode = "wallpaper";
                            } else {
                                Appearance.accentColor = swatch.modelData.value;
                                Appearance.accentMode = "custom";
                            }
                        }
                    }
                }
            }
        }

        Label {
            text: swatches.hoveredLabel || swatches.selectedLabel
            color: Theme.color.textSecondary
            font.pixelSize: Theme.font.small
        }
    }

    ColumnLayout {
        spacing: 14

        SectionTitle {
            text: qsTr("Pencere düğmeleri")
        }

        RowLayout {
            spacing: Theme.spacing.lg

            SettingLabel {
                Layout.preferredWidth: 200
                text: qsTr("Konum")
                info: qsTr("Kapat, küçült ve büyüt düğmelerinin başlık çubuğunun hangi tarafında duracağı. Değişiklik açık pencerelere hemen uygulanır.")
            }

            SegmentedControl {
                options: [{ value: "left", label: qsTr("Sol") }, { value: "right", label: qsTr("Sağ") }]
                value: Appearance.windowButtonSide
                onSelected: value => Appearance.windowButtonSide = value
            }
        }

        Row {
            spacing: Theme.spacing.md

            Repeater {
                model: [{ value: "icons", label: qsTr("Simgeler") },
                    { value: "colored", label: qsTr("Renkli daireler") }]

                OptionCard {
                    id: styleCard

                    required property var modelData

                    label: modelData.label
                    selected: Appearance.windowButtonStyle === modelData.value
                    onChosen: Appearance.windowButtonStyle = modelData.value

                    Rectangle {
                        width: 250
                        height: 46
                        radius: Theme.radius.sm
                        color: Theme.color.surfaceWindow
                        border.color: Theme.color.border
                        clip: true

                        WindowTitleBar {
                            anchors.fill: parent
                            anchors.margins: 1
                            color: "transparent"
                            app: "Dosyalar"
                            title: qsTr("Ev")
                            buttonStyle: styleCard.modelData.value
                        }
                    }
                }
            }
        }
    }
}
