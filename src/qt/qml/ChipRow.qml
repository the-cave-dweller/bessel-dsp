// Chips in one line, which moves sideways when they do not fit.
import QtQuick

Flickable {
    id: root

    default property alias content: line.data

    width: parent ? parent.width : implicitWidth
    implicitWidth: 320
    implicitHeight: 44
    contentWidth: line.width
    boundsBehavior: Flickable.StopAtBounds
    flickableDirection: Flickable.HorizontalFlick
    clip: true
    // From right to left the first chip is at the other end.
    function toStart() { contentX = app.rtl ? Math.max(0, contentWidth - width) : 0; }
    onWidthChanged: toStart()
    onContentWidthChanged: toStart()

    // Brings a chip into view.
    function reveal(chip) {
        const x = chip.x + line.x;
        contentX = Math.max(0, Math.min(Math.max(0, contentWidth - width), x + chip.width / 2 - width / 2));
    }

    Row {
        id: line
        spacing: 8
    }
}
