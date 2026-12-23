// Seçim kutusu (Figma: Seçim kutusu). Tıklamayı içinde bulunduğu satır ya da kart alır.
import QtQuick
import QtQuick.Shapes

Rectangle {
    id: root

    property bool checked: false

    implicitWidth: 20
    implicitHeight: 20
    radius: 6
    color: checked ? Theme.color.accent : "transparent"
    border.width: checked ? 0 : 1.5
    border.color: Theme.color.textSecondary

    Shape {
        anchors.centerIn: parent
        width: 24
        height: 24
        scale: 14 / 24
        visible: root.checked
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: Theme.color.textOnAccent
            strokeWidth: 3
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin

            PathSvg {
                path: "M5 12.5l4.5 4.5L19 7.5"
            }
        }
    }
}
