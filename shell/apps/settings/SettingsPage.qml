// Ayarlar sayfalarının ortak düzeni: sayfa başlığı ve altında bölümler, kenar boşlukları Figma'daki gibi.
// Sayfada açıklama yazısı olmaz, açıklamalar SettingLabel'ın bilgi balonunda durur.
import QtQuick
import QtQuick.Layouts

import Ankaros.UI

Item {
    id: root

    property string title
    // Alt sayfada başlığın yanında geri oku görünür
    property bool canGoBack: false
    default property alias content: column.data

    signal back

    // Pencereye sığmayan sayfa kaydırılır
    Flickable {
        anchors.fill: parent
        contentHeight: column.y + column.implicitHeight + Theme.spacing.xl
        interactive: contentHeight > height
        clip: interactive
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: column

            x: 32
            y: Theme.spacing.xl
            width: parent.width - 64
            spacing: 22

            RowLayout {
                spacing: 8

                HoverButton {
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    Layout.leftMargin: -6
                    visible: root.canGoBack
                    onClicked: root.back()

                    Icon {
                        anchors.centerIn: parent
                        name: "chevronLeft"
                        size: 18
                    }
                }

                Label {
                    Layout.maximumWidth: column.width - 40
                    text: root.title
                    textFormat: Text.PlainText
                    font.pixelSize: Theme.font.title
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }
            }
        }
    }
}
