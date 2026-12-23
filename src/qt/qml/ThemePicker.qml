// The themes, each with a sample of its colours, four in a row. A touch
// applies one to the whole program.
import QtQuick
import QtQuick.Controls.Material

Rectangle {
    id: root

    // The first one only has its accent: it is made from nothing else.
    readonly property var themes: [theme.all[0]].concat(settings.swatches(theme.dark))
    readonly property int columns: 4
    readonly property real cell: (width - 16 - (columns - 1) * grid.spacing) / columns

    width: parent ? parent.width : implicitWidth
    implicitWidth: 320
    height: grid.height + 16
    radius: 18
    color: theme.card
    Material.foreground: theme.onSurface

    // A quarter of the circle for each of the other two colours: what a clip
    // leaves of a whole one.
    Grid {
        id: grid
        x: 8
        y: 8
        columns: root.columns
        spacing: 4
        Repeater {
            model: root.themes.length // the buttons stay when the colours change
            AbstractButton {
                id: button
                required property int index
                readonly property var spec: root.themes[index]
                readonly property bool chosen: prefs.theme === spec.id
                readonly property color ink: chosen ? theme.onSecondaryContainer : theme.onSurface

                width: root.cell
                height: 98
                text: T[spec.title]
                focusPolicy: Qt.TabFocus
                Accessible.role: Accessible.RadioButton
                Accessible.checked: chosen
                onClicked: prefs.theme = spec.id
                contentItem: Item {
                    Rectangle {
                        id: swatch
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: 8
                        width: 40
                        height: 40
                        radius: 20
                        color: button.spec.primary
                        Item {
                            visible: button.spec.surface !== undefined
                            y: 20
                            width: 20
                            height: 20
                            clip: true
                            Rectangle {
                                x: 0
                                y: -20
                                width: 40
                                height: 40
                                radius: 20
                                color: button.spec.surface ?? "transparent"
                            }
                        }
                        Item {
                            visible: button.spec.container !== undefined
                            x: 20
                            y: 20
                            width: 20
                            height: 20
                            clip: true
                            Rectangle {
                                x: -20
                                y: -20
                                width: 40
                                height: 40
                                radius: 20
                                color: button.spec.container ?? "transparent"
                            }
                        }
                        Rectangle {
                            visible: button.spec.outline !== undefined
                            anchors.fill: parent
                            radius: 20
                            color: "transparent"
                            border.width: 1
                            border.color: button.spec.outline ?? "transparent"
                        }
                    }
                    Label {
                        anchors.top: swatch.bottom
                        anchors.topMargin: 6
                        width: parent.width
                        text: button.text
                        color: button.ink
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                }
                background: Rectangle {
                    radius: 14
                    color: button.chosen ? theme.secondaryContainer : Qt.alpha(theme.onSurface, button.down ? 0.1 : 0)
                    border.width: button.visualFocus ? 2 : 0
                    border.color: theme.primary
                }
            }
        }
    }
}
