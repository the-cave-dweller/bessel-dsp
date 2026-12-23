// A round control turned with the finger, for values that are set by ear.
//
// The finger turns it by the angle it goes around the centre, from wherever
// it lands: nothing jumps on touch. A touch that does not move, or that goes
// towards the centre or away from it, is not a turn: the page scrolls.
import QtQuick
import QtQuick.Shapes
import QtQuick.Controls.Material

Item {
    id: root

    property var store: dsp
    property string key
    property string title
    property real from: 0
    property real to: 1
    property string unit
    property int digits: 1
    property real step: 0           // 0: one unit of the last digit
    property var textFor

    readonly property real sweep: 270           // the gap is at the bottom
    readonly property real share: to > from ? (number.value - from) / (to - from) : 0

    width: parent ? parent.width : implicitWidth
    implicitWidth: 140
    implicitHeight: dial.height + label.implicitHeight + 18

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

    Item {
        id: dial

        // Names that accessibility looks for.
        readonly property real value: number.value
        readonly property real minimumValue: root.from
        readonly property real maximumValue: root.to
        readonly property real stepSize: number.stride

        readonly property real radius: width / 2 - 7
        readonly property real angle: root.share * root.sweep - root.sweep / 2 // from the top

        anchors.horizontalCenter: parent.horizontalCenter
        y: 6
        width: 124
        height: 124
        opacity: root.enabled ? 1 : 0.4
        activeFocusOnTab: true
        Accessible.role: Accessible.Slider
        Accessible.name: root.title
        Accessible.description: number.text
        Accessible.onIncreaseAction: number.set(number.value + number.stride)
        Accessible.onDecreaseAction: number.set(number.value - number.stride)
        Accessible.onPressAction: number.type()

        // The ring is for who moves with the keys.
        property bool keyboard: true
        Keys.onPressed: event => {
            keyboard = true;
            event.accepted = number.pressed(event.key);
        }
        Keys.onReturnPressed: number.type()
        Keys.onEnterPressed: number.type()

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: 7
                strokeColor: Qt.alpha(theme.onSurface, 0.14)
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                PathAngleArc {
                    centerX: 62; centerY: 62
                    radiusX: dial.radius; radiusY: dial.radius
                    startAngle: -90 - root.sweep / 2
                    sweepAngle: root.sweep
                }
            }
            ShapePath {
                strokeWidth: 7
                strokeColor: theme.primary
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                PathAngleArc {
                    centerX: 62; centerY: 62
                    radiusX: dial.radius; radiusY: dial.radius
                    startAngle: -90 - root.sweep / 2
                    sweepAngle: Math.max(0.1, root.share * root.sweep)
                }
            }
        }
        // The body and the mark that turns with it.
        Rectangle {
            anchors.centerIn: parent
            width: 2 * (dial.radius - 11)
            height: width
            radius: width / 2
            color: Qt.alpha(theme.onSurface, 0.07)
        }
        Rectangle {
            visible: dial.activeFocus && dial.keyboard
            anchors.centerIn: parent
            width: 2 * (dial.radius - 11)
            height: width
            radius: width / 2
            color: "transparent"
            border.width: 2
            border.color: Qt.alpha(theme.primary, 0.6)
        }
        Rectangle {
            readonly property real turn: dial.angle * Math.PI / 180
            width: 9
            height: 9
            radius: 4.5
            x: dial.width / 2 + (dial.radius - 21) * Math.sin(turn) - width / 2
            y: dial.height / 2 - (dial.radius - 21) * Math.cos(turn) - height / 2
            color: theme.primary
        }
        Label {
            anchors.centerIn: parent
            text: number.text
            color: theme.onSurface
            font.pixelSize: 15
            font.weight: Font.Bold
        }

        MouseArea {
            id: area
            property real startX: 0
            property real startY: 0
            property real angle: 0      // of the pointer of the knob
            property real finger: 0     // of the finger
            property bool turning: false

            anchors.fill: parent
            preventStealing: turning

            function fromCentre(x, y) { return Math.hypot(x - width / 2, y - height / 2); }
            // Degrees from the top, clockwise. Next to the centre a small
            // move is a large turn: there is no angle there.
            function angleAt(x, y) {
                return fromCentre(x, y) < 12 ? NaN : Math.atan2(x - width / 2, height / 2 - y) * 180 / Math.PI;
            }
            // If the finger went around the centre more than along the radius.
            function around(x, y) {
                const r = fromCentre(startX, startY);
                if (r < 12)
                    return false;
                const rx = (startX - width / 2) / r, ry = (startY - height / 2) / r, dx = x - startX, dy = y - startY;
                return Math.abs(dx * ry - dy * rx) > Math.abs(dx * rx + dy * ry);
            }

            onPressed: mouse => {
                startX = mouse.x;
                startY = mouse.y;
                turning = false;
                dial.keyboard = false;
            }
            onPositionChanged: mouse => {
                const now = angleAt(mouse.x, mouse.y);
                if (isNaN(now))
                    return;
                if (!turning) {
                    if (Math.hypot(mouse.x - startX, mouse.y - startY) < 8 || !around(mouse.x, mouse.y))
                        return;
                    turning = true;
                    dial.forceActiveFocus(Qt.MouseFocusReason);
                    angle = dial.angle;
                    finger = now;
                    return;
                }
                let turned = now - finger;
                if (turned > 180)
                    turned -= 360;
                else if (turned < -180)
                    turned += 360;
                finger = now;
                angle = Math.max(-root.sweep / 2, Math.min(root.sweep / 2, angle + turned));
                number.set(root.from + (angle / root.sweep + 0.5) * (root.to - root.from));
            }
            onReleased: mouse => {
                // A touch on the number, without moving: type the value.
                if (!turning && Math.hypot(mouse.x - startX, mouse.y - startY) < 8 && fromCentre(startX, startY) < 30)
                    number.type();
                turning = false;
            }
            onCanceled: turning = false
        }
    }
    Label {
        id: label
        anchors.top: dial.bottom
        anchors.topMargin: 2
        width: root.width
        text: root.title
        color: root.Material.foreground
        opacity: root.enabled ? 0.7 : 0.4
        font.pixelSize: 13
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
    }
}
