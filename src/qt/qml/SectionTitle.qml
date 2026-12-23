// The small title over a group.
import QtQuick
import QtQuick.Controls.Material

Label {
    width: parent ? parent.width : implicitWidth
    leftPadding: 14
    rightPadding: 14
    topPadding: 8
    color: theme.primary
    font.pixelSize: 13
    font.weight: Font.Bold
    horizontalAlignment: Text.AlignLeft
    wrapMode: Text.Wrap
    Accessible.role: Accessible.Heading
}
