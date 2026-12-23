// Ayarlar › Varsayılan uygulamalar: dosya türlerinin hangi uygulamayla açılacağı. Seçimler
// ~/.config/mimeapps.list'e yazılır (docs/dosyalar.md). Figma: "Faz 7 · Dosya açma".
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Ankaros.Files
import Ankaros.UI

SettingsPage {
    id: root

    // { id, label, apps: [{ id, name }] }, varsayılan başta
    property var categories: FileManager.openerCategories()

    // Uygulama kurulup pencereye dönülünce liste güncellenir
    readonly property bool windowActive: Window.active

    title: qsTr("Varsayılan uygulamalar")
    onWindowActiveChanged: if (windowActive) categories = FileManager.openerCategories()

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: column.implicitHeight + 16
        radius: 14
        color: Theme.color.surfaceHover

        Column {
            id: column

            y: 8
            width: parent.width

            Repeater {
                model: root.categories

                RowLayout {
                    id: row

                    required property var modelData
                    readonly property var current: modelData.apps[0] ?? null

                    width: column.width
                    height: 46

                    Label {
                        Layout.fillWidth: true
                        Layout.leftMargin: 16
                        text: row.modelData.label
                    }

                    HoverButton {
                        id: selector

                        Layout.preferredWidth: 190
                        Layout.preferredHeight: 34
                        Layout.rightMargin: 12
                        radius: 10
                        restColor: Theme.color.surfaceWindow
                        border.width: 1
                        border.color: Theme.color.border
                        onClicked: {
                            // Kurulu uygulama yoksa mağazada aranır
                            if (!row.current)
                                FileManager.start(["ankaros-packages", "--search", row.modelData.label]);
                            else
                                popup.show(selector, row.modelData);
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 10
                            spacing: 8

                            AppIcon {
                                visible: row.current !== null
                                size: 22
                                app: row.current?.name ?? ""
                            }

                            Label {
                                Layout.fillWidth: true
                                Layout.leftMargin: row.current ? 0 : 4
                                text: row.current?.name ?? qsTr("Mağazada bul")
                                color: row.current ? Theme.color.textPrimary : Theme.color.accent
                                elide: Text.ElideRight
                            }

                            Icon {
                                name: row.current ? "chevronDown" : "chevronRight"
                                size: 14
                            }
                        }
                    }
                }
            }
        }
    }

    // Seçim listesi: sayfa kaydırıldığında kesilmesin diye sayfanın üstünde
    MouseArea {
        id: popup

        property var category: null

        function show(item: Item, category: var) {
            const position = item.mapToItem(root, 0, item.height + 4);
            popup.category = category;
            list.x = position.x;
            list.y = Math.max(8, Math.min(position.y, root.height - list.height - 8));
            visible = true;
        }

        parent: root
        anchors.fill: parent
        visible: false
        z: 1
        onPressed: visible = false
        onWheel: wheel => wheel.accepted = true

        Rectangle {
            id: list

            width: 190
            height: 12 + 36 * (popup.category?.apps.length ?? 0)
            radius: Theme.radius.md
            color: Theme.color.surfaceWindow
            border.color: Theme.color.border

            Column {
                x: 6
                y: 6
                width: parent.width - 12

                Repeater {
                    model: popup.category?.apps ?? []

                    HoverButton {
                        id: option

                        required property var modelData
                        required property int index

                        width: parent?.width ?? 0
                        height: 36
                        radius: Theme.radius.sm
                        restColor: index === 0 ? Theme.color.accentSoft : "transparent"
                        onClicked: {
                            popup.visible = false;
                            FileManager.setDefaultOpener(popup.category.id, modelData.id);
                            root.categories = FileManager.openerCategories();
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 8

                            AppIcon {
                                size: 22
                                app: option.modelData.name
                            }

                            Label {
                                Layout.fillWidth: true
                                text: option.modelData.name
                                color: option.index === 0 ? Theme.color.accent : Theme.color.textPrimary
                                font.weight: option.index === 0 ? Font.DemiBold : Font.Normal
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }
    }
}
