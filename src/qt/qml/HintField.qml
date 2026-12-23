// A field of one line that is as low as a button: its hint goes away when
// there is text, in place of moving to a line of its own.
//
// From the template and not from Material: that one has, from Qt 6.9, a menu
// that is not in the language of the program.
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Templates as Templates

Templates.TextField {
    id: root

    property string hint
    property string name            // of an icon before the text

    implicitWidth: 120
    implicitHeight: 44
    color: theme.onSurface
    selectionColor: theme.primary
    selectedTextColor: theme.onPrimary
    topPadding: 0
    bottomPadding: 0
    leftPadding: name && !app.rtl ? 42 : 12
    rightPadding: name && app.rtl ? 42 : 12
    verticalAlignment: TextInput.AlignVCenter
    font.pixelSize: 15
    selectByMouse: true
    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
    Accessible.name: hint
    background: Rectangle {
        radius: 12
        color: Qt.alpha(theme.onSurface, 0.07)
        border.width: root.activeFocus ? 2 : 0
        border.color: theme.primary
        Icon {
            visible: root.name
            name: root.name
            size: 20
            opacity: 0.7
            x: app.rtl ? parent.width - width - 12 : 12
            anchors.verticalCenter: parent.verticalCenter
        }
        Label {
            visible: root.length === 0 && root.preeditText === ""
            x: root.leftPadding
            width: parent.width - root.leftPadding - root.rightPadding
            anchors.verticalCenter: parent.verticalCenter
            text: root.hint
            font.pixelSize: root.font.pixelSize
            opacity: 0.6
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignLeft
        }
    }
}
