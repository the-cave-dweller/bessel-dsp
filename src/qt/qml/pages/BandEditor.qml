// The editor of the equalizers of fixed bands: a knob in each band, moved up
// and down with the finger. What it does is heard while it moves, and undone
// when the sheet is closed without OK.
import QtQuick
import QtQuick.Controls.Material
import ".."

Sheet {
    id: root

    property string key: "eq_bands"
    readonly property bool equalizer: key === "eq_bands"
    readonly property string stored: dsp[key]
    property string before          // what it was
    property string written         // what this sheet wrote last
    property bool kept: false

    title: equalizer ? T.eq_enable : T.compander_enable
    gap: 8

    // Another profile may be loaded behind the sheet, when the output changes:
    // giving back the old bands would lose the ones of that profile.
    onStoredChanged: if (stored !== written) before = stored
    onAboutToShow: before = written = stored
    onAboutToHide: if (!kept && stored !== before) dsp[key] = before

    function put(band, gain) {
        const to = view.snapped(gain);
        view.selected = band;
        if (to === view.selectedGain)
            return;
        writing(() => equalizers.setGain(key, band, to));
    }
    function writing(change) {
        const was = before;
        change();
        written = dsp[key];
        before = was;
    }
    function type() {
        const band = view.selected;
        ui.prompt(view.selectedName + " Hz", app.fixed(view.selectedGain, view.digits), typed => put(band, app.typed(typed)), {
            hint: app.number(view.least) + "dB … " + app.number(view.most) + "dB",
            check: typed => {
                const v = app.typed(typed);
                return v >= view.least && v <= view.most ? "" : T.slider_dialog_format_error;
            }
        });
    }

    // The keys and the screen reader talk to this item and not to the curve:
    // an item made in C++ does not have every property of one of Qt Quick.
    Item {
        id: holder
        x: 12
        width: parent.width - 24
        height: Math.max(180, Math.min(320, (root.parent ? root.parent.height : 700) - 300))
        activeFocusOnTab: true
        Accessible.role: Accessible.Slider
        Accessible.name: view.selectedName + " Hz"
        Accessible.description: app.fixed(view.selectedGain, view.digits) + "dB"
        Accessible.onIncreaseAction: root.put(view.selected, view.selectedGain + view.step)
        Accessible.onDecreaseAction: root.put(view.selected, view.selectedGain - view.step)
        Keys.onPressed: event => {
            const big = event.modifiers & Qt.ShiftModifier ? 5 : 1;
            event.accepted = true;
            switch (event.key) {
            case Qt.Key_Left: view.selected--; break;
            case Qt.Key_Right: view.selected++; break;
            case Qt.Key_Up: root.put(view.selected, view.selectedGain + view.step * big); break;
            case Qt.Key_Down: root.put(view.selected, view.selectedGain - view.step * big); break;
            case Qt.Key_PageUp: root.put(view.selected, view.selectedGain + view.step * 10); break;
            case Qt.Key_PageDown: root.put(view.selected, view.selectedGain - view.step * 10); break;
            case Qt.Key_Home: root.put(view.selected, 0); break;
            default: event.accepted = false;
            }
        }
        Curve {
            id: view
            anchors.fill: parent
            kind: root.key
            knobs: true
            // On a sheet nothing scrolls under it: the touch is taken at once.
            MouseArea {
                property int held: -1
                anchors.fill: parent
                preventStealing: true
                cursorShape: Qt.SizeVerCursor
                onPressed: mouse => {
                    holder.forceActiveFocus(Qt.MouseFocusReason);
                    held = view.nearest(mouse.x);
                    root.put(held, view.gainAt(mouse.y));
                }
                onPositionChanged: mouse => root.put(held, view.gainAt(mouse.y))
            }
        }
    }
    // The band last touched: its value a step at a time, or typed.
    Item {
        width: parent.width
        height: 46
        Row {
            anchors.centerIn: parent
            spacing: 6
            IconButton { name: "remove"; text: T.number_box_decrement; onClicked: root.put(view.selected, view.selectedGain - view.step) }
            AbstractButton {
                width: Math.max(170, value.implicitWidth + 28)
                height: 44
                focusPolicy: Qt.TabFocus
                text: T.slider_dialog_title + ": " + value.text
                onClicked: root.type()
                contentItem: Item {
                    Label {
                        id: value
                        anchors.centerIn: parent
                        text: view.selectedName + " Hz: " + app.fixed(view.selectedGain, view.digits) + "dB"
                        color: theme.onSurface
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                    }
                }
                background: Rectangle {
                    radius: 12
                    color: Qt.alpha(theme.onSurface, parent.down ? 0.14 : 0.06)
                    border.width: parent.visualFocus ? 2 : 0
                    border.color: theme.primary
                }
            }
            IconButton { name: "add"; text: T.number_box_increment; onClicked: root.put(view.selected, view.selectedGain + view.step) }
        }
    }
    ChipRow {
        id: presets
        readonly property int current: root.equalizer ? equalizers.presetOf(root.stored) : -1
        visible: root.equalizer
        x: 12
        width: parent.width - 24
        Repeater {
            model: root.equalizer ? equalizers.presets : []
            Chip {
                required property var modelData
                required property int index
                text: T[modelData.title]
                chosen: index === presets.current
                onClicked: root.writing(() => equalizers.setGains(root.key, modelData.gains))
            }
        }
    }
    buttons: [
        TextButton { visible: !root.equalizer; text: T.geq_reset; onClicked: root.writing(() => equalizers.setGains(root.key, [])) },
        TextButton { text: T.x_cancel; onClicked: root.close() },
        TextButton {
            text: T.x_ok
            suggested: true
            onClicked: {
                root.kept = true;
                root.close();
            }
        }
    ]
}
