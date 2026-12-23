// A slider on its own. The one of Qt takes a touch the moment it lands, so a
// finger that starts on it while scrolling the page changes a setting. Here a
// touch is a drag only once it moves sideways; before that, the page may take
// it. A tap moves the handle there.
import QtQuick
import QtQuick.Controls.Material

Item {
    id: root

    property real from: 0
    property real to: 1
    property real value: 0
    property real stride: (to - from) / 100
    property string label           // for screen readers
    signal moved(real value)        // while it moves

    readonly property real pad: 10  // the handle does not reach outside of the item
    readonly property real share: to > from ? Math.max(0, Math.min(1, (value - from) / (to - from))) : 0
    readonly property real position: app.rtl ? 1 - share : share

    // Names that accessibility looks for.
    property alias minimumValue: root.from
    property alias maximumValue: root.to
    property alias stepSize: root.stride

    implicitWidth: 160
    implicitHeight: 44
    activeFocusOnTab: true
    opacity: enabled ? 1 : 0.45
    Accessible.role: Accessible.Slider
    Accessible.name: label
    Accessible.onIncreaseAction: move(value + stride)
    Accessible.onDecreaseAction: move(value - stride)

    function move(v) { moved(Math.max(from, Math.min(to, v))); }
    function valueAt(x) {
        const f = Math.max(0, Math.min(1, (x - pad) / Math.max(1, width - 2 * pad)));
        return from + (app.rtl ? 1 - f : f) * (to - from);
    }

    Keys.onPressed: event => {
        keyboard = true;
        const forward = app.rtl ? Qt.Key_Left : Qt.Key_Right, back = app.rtl ? Qt.Key_Right : Qt.Key_Left;
        event.accepted = true;
        switch (event.key) {
        case forward: case Qt.Key_Up: case Qt.Key_Plus: move(value + stride); break;
        case back: case Qt.Key_Down: case Qt.Key_Minus: move(value - stride); break;
        case Qt.Key_PageUp: move(value + stride * 10); break;
        case Qt.Key_PageDown: move(value - stride * 10); break;
        case Qt.Key_Home: move(from); break;
        case Qt.Key_End: move(to); break;
        default: event.accepted = false;
        }
    }

    Rectangle {
        id: track
        x: root.pad
        width: root.width - 2 * root.pad
        height: 4
        radius: 2
        anchors.verticalCenter: parent.verticalCenter
        color: Qt.alpha(theme.onSurface, 0.16)
        Rectangle {
            x: app.rtl ? parent.width - width : 0
            width: parent.width * root.share
            height: parent.height
            radius: 2
            color: theme.primary
        }
    }
    Rectangle {
        x: root.pad + track.width * root.position - width / 2
        anchors.verticalCenter: parent.verticalCenter
        width: area.dragging ? 24 : 20
        height: width
        radius: width / 2
        color: theme.primary
        Rectangle {
            anchors.centerIn: parent
            visible: root.activeFocus && root.keyboard
            width: 34
            height: 34
            radius: 17
            color: Qt.alpha(theme.primary, 0.25)
        }
    }

    // The ring is for who moves with the keys.
    property bool keyboard: true
    function touched() {
        forceActiveFocus(Qt.MouseFocusReason);
        keyboard = false;
    }

    MouseArea {
        id: area
        property real startX: 0
        property real startY: 0
        property bool dragging: false

        anchors.fill: parent
        preventStealing: dragging
        onPressed: mouse => {
            startX = mouse.x;
            startY = mouse.y;
            dragging = false;
        }
        onPositionChanged: mouse => {
            const dx = Math.abs(mouse.x - startX), dy = Math.abs(mouse.y - startY);
            if (!dragging) {
                if (dx < 8 || dy >= dx)
                    return;
                dragging = true;
                root.touched();
            }
            root.move(root.valueAt(mouse.x));
        }
        onReleased: mouse => {
            if (!dragging && Math.abs(mouse.x - startX) < 8 && Math.abs(mouse.y - startY) < 8) {
                root.touched();
                root.move(root.valueAt(startX));
            }
            dragging = false;
        }
        onCanceled: dragging = false
    }
}
