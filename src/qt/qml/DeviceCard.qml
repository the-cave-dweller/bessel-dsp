// The output in use: its name, what the processing is doing, the processor
// time it takes and the level of what plays.
import QtQuick
import QtQuick.Controls.Material

Rectangle {
    id: root

    width: parent ? parent.width : implicitWidth
    implicitWidth: 320
    height: row.height + 10
    radius: 18
    color: theme.card
    Material.foreground: theme.onSurface

    ActionRow {
        id: row
        y: 3
        title: status.output
        subtitle: status.text
        name: status.outputIcon
        onActivated: prefs.profiles ? settings.profileMenu() : nav.open("settings:audio")
        Label {
            horizontalAlignment: Text.AlignRight
            text: status.load
            visible: text
            opacity: 0.7
            font.pixelSize: 13
            font.features: { "tnum": 1 }
            Accessible.name: T.x_load + ": " + text
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 5
        x: 18
        width: root.width - 36
        height: 3
        radius: 1.5
        color: theme.surfaceVariant
        Rectangle {
            x: app.rtl ? parent.width - width : 0
            width: parent.width * status.level
            height: parent.height
            radius: 1.5
            color: theme.primary
        }
    }
}
