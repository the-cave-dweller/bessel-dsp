// An icon of the program, in the colour of the text around it.
import QtQuick
import QtQuick.Controls.Material

Image {
    id: root

    property string name            // "power_settings"; see data/icons
    property int size: 24
    property color color: root.Material.foreground

    width: size
    height: size
    sourceSize: Qt.size(size, size)
    source: name ? "image://icon/" + name + "/" + String(color).slice(1) : ""
    Accessible.ignored: true
}
