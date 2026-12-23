// What a list says when it has nothing.
import QtQuick
import QtQuick.Controls.Material

Label {
    width: parent ? parent.width : implicitWidth
    padding: 26
    horizontalAlignment: Text.AlignHCenter
    wrapMode: Text.Wrap
    opacity: 0.7
}
