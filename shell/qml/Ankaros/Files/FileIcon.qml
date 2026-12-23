// Dosya türünün renkli simgesi (Figma: Dosya/Klasör, Dosya/PDF...). Ad FolderModel'in icon rolünden gelir.
import QtQuick
import QtQuick.Layouts

Image {
    property string name: "unknown"
    property int size: 48

    width: size
    height: size
    // Resmin kendi boyutu SVG'ninkidir (64), yerleşimler onu değil istenen boyutu kullansın
    Layout.preferredWidth: size
    Layout.preferredHeight: size
    // SVG istenen boyutta çizilir, ekranın piksel yoğunluğunu Qt hesaba katar
    sourceSize: Qt.size(size, size)
    source: name.length > 0 ? Qt.resolvedUrl("icons/" + name + ".svg") : ""
}
