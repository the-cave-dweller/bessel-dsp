// The rules of a number with limits, shared by the slider and the knob.
import QtQuick

QtObject {
    property var store
    property string key
    property string title
    property real from
    property real to
    property string unit
    property int digits
    property real step              // 0: one unit of the last digit
    property var textFor            // function(value) → text, instead of the number

    readonly property real unitStep: step > 0 ? step : Math.pow(10, -digits)
    // The keys move by a hundredth of the range, at least one step.
    readonly property real stride: Math.max(unitStep, Math.round((to - from) / 100 / unitStep) * unitStep)
    readonly property real value: Math.max(from, Math.min(to, store[key]))
    readonly property string text: textFor ? textFor(value) : plain(value)

    function plain(v) { return app.fixed(v, digits) + unit; }
    function snap(v) {
        const scale = Math.pow(10, digits);
        return Math.max(from, Math.min(to, Math.round(Math.round(v / unitStep) * unitStep * scale) / scale));
    }
    function set(v) {
        const s = snap(v);
        if (s !== store[key])
            store[key] = s;
    }
    function type() {
        const low = from, high = to;
        ui.prompt(title, app.number(store[key]), typed => set(app.typed(typed)), {
            hint: plain(from) + " … " + plain(to),
            check: typed => {
                const v = app.typed(typed);
                return v >= low && v <= high ? "" : T.slider_dialog_format_error;
            }
        });
    }
    // True when the key was used.
    function pressed(key) {
        switch (key) {
        case Qt.Key_Left: case Qt.Key_Down: case Qt.Key_Minus: set(value - stride); return true;
        case Qt.Key_Right: case Qt.Key_Up: case Qt.Key_Plus: set(value + stride); return true;
        case Qt.Key_PageDown: set(value - stride * 10); return true;
        case Qt.Key_PageUp: set(value + stride * 10); return true;
        case Qt.Key_Home: set(from); return true;
        case Qt.Key_End: set(to); return true;
        default: return false;
        }
    }
}
