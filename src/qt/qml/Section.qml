// A title and a card with rows, for the pages of settings.
import QtQuick
import QtQuick.Controls.Material

Column {
    id: root

    property string title
    default property alias content: rows.data

    width: parent ? parent.width : implicitWidth
    spacing: 6
    SectionTitle {
        visible: root.title
        text: root.title
    }
    Rectangle {
        width: root.width
        height: rows.height
        radius: 18
        color: theme.card
        Material.foreground: theme.onSurface
        Rows {
            id: rows
            topPadding: 6
            bottomPadding: 6
        }
    }
}
