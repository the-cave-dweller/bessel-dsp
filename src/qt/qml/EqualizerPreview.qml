// Where a card shows the curve of an equalizer: a touch opens its editor.
// For now it is a row; whoever draws the curves replaces the inside of this
// file, and the cards stay as they are.
import QtQuick
import QtQuick.Controls.Material

ActionRow {
    property string key             // the setting that holds the curve
    property string route           // the screen that edits it

    name: "equalizer"
    arrow: true
    onActivated: nav.open(route, { title: title })
}
