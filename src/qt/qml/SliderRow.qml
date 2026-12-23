// A number: its title, a slider and its value, which can be touched to type
// it. The setting is written while the slider moves.
import QtQuick
import QtQuick.Controls.Material

Item {
    id: root

    property var store: dsp
    property string key
    property string title
    property real from: 0
    property real to: 1
    property string unit
    property int digits: 2
    property real step: 0           // 0: one unit of the last digit
    property var textFor            // function(value) → text to show instead of the number

    width: parent ? parent.width : implicitWidth
    implicitWidth: 320
    implicitHeight: label.implicitHeight + 44 + 4

    Numeric {
        id: number
        store: root.store
        key: root.key
        title: root.title
        from: root.from
        to: root.to
        unit: root.unit
        digits: root.digits
        step: root.step
        textFor: root.textFor
    }
    Label {
        id: label
        x: 18
        y: 8
        width: root.width - 36
        text: root.title
        color: root.Material.foreground
        opacity: root.enabled ? 1 : 0.45
        font.pixelSize: 15
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignLeft
    }
    AppSlider {
        anchors.left: parent.left
        anchors.leftMargin: 8
        anchors.right: value.left
        anchors.rightMargin: 2
        anchors.bottom: parent.bottom
        from: root.from
        to: root.to
        value: number.value
        stride: number.stride
        label: root.title
        onMoved: v => number.set(v)
    }
    AbstractButton {
        id: value
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.bottom: parent.bottom
        width: Math.max(80, shown.implicitWidth + 12)
        height: 44
        focusPolicy: Qt.TabFocus
        text: T.slider_dialog_title + ": " + root.title
        Accessible.description: number.text
        onClicked: number.type()
        contentItem: Item {
            Label {
                id: shown
                anchors.centerIn: parent
                text: number.text
                color: root.Material.foreground
                opacity: root.enabled ? 1 : 0.45
                font.pixelSize: 15
                font.weight: Font.DemiBold
                font.features: { "tnum": 1 }
            }
        }
        background: Rectangle {
            radius: 12
            color: Qt.alpha(theme.onSurface, value.down ? 0.1 : 0)
            border.width: value.visualFocus ? 2 : 0
            border.color: theme.primary
        }
    }
}
