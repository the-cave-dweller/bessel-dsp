// A number to type, with − and + at its sides, and what is wrong with it.
// `value` is what it starts with; show() changes it later.
import QtQuick
import QtQuick.Controls.Material

Column {
    id: root

    property string label
    property string unit
    property real from: 0
    property real to: 1
    property int digits: 2
    property string error           // what to say outside of the range
    property var step: (v, d) => v + d // function(value, 1 or -1) → the next one
    property real value: 0
    signal edited(real value)       // only with good ones

    property real last: value
    property bool good: true

    width: parent ? parent.width : implicitWidth
    topPadding: 6
    bottomPadding: 6
    spacing: 2

    function inRange(v) { return v >= from && v <= to; }
    // Shows the complaint, or tells the value when it is good.
    function check() {
        const v = app.typed(field.text);
        good = inRange(v);
        if (good) {
            last = v;
            edited(v);
        }
        return good;
    }
    function move(d) {
        const v = app.typed(field.text);
        field.text = app.number(Math.max(from, Math.min(to, step(inRange(v) ? v : last, d))), digits);
        check();
    }
    // The value changed somewhere else.
    function show(v) {
        last = v;
        // What is being typed may have more digits than the setting keeps.
        const shown = app.typed(field.text);
        if (inRange(shown) && Math.abs(shown - v) < 1e-5)
            return;
        field.text = app.number(v, digits);
        good = true;
    }
    Component.onCompleted: field.text = app.number(last, digits)

    Label {
        width: parent.width
        text: root.label + (root.unit ? " (" + root.unit + ")" : "")
        color: root.Material.foreground
        opacity: 0.7
        font.pixelSize: 13
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
    }
    Item {
        width: parent.width
        height: 46
        IconButton {
            id: less
            anchors.left: parent.left
            name: "remove"
            text: T.number_box_decrement
            onClicked: root.move(-1)
        }
        TextField {
            id: field
            anchors.left: less.right
            anchors.right: more.left
            anchors.leftMargin: 6
            anchors.rightMargin: 6
            height: parent.height
            padding: 8
            topPadding: 8
            bottomPadding: 8
            color: root.Material.foreground
            font.pixelSize: 15
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            selectByMouse: true
            inputMethodHints: Qt.ImhFormattedNumbersOnly
            Accessible.name: root.label
            onTextEdited: root.check()
            Keys.onUpPressed: root.move(1)
            Keys.onDownPressed: root.move(-1)
            background: Rectangle {
                radius: 10
                color: Qt.alpha(theme.onSurface, 0.08)
                border.width: !root.good || field.activeFocus ? 2 : 0
                border.color: root.good ? theme.primary : theme.error
            }
        }
        IconButton {
            id: more
            anchors.right: parent.right
            name: "add"
            text: T.number_box_increment
            onClicked: root.move(1)
        }
    }
    Label {
        visible: !root.good
        width: parent.width
        text: root.error
        color: theme.error
        font.pixelSize: 13
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
    }
}
