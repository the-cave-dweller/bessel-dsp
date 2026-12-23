// Asks for a text and says what is wrong with it while it is typed.
import QtQuick
import QtQuick.Controls.Material

DialogBox {
    id: root

    property string value
    property string hint
    property bool multiline: false
    property var check: () => ""
    readonly property string typed: multiline ? area.text : field.text
    readonly property string complaint: check(typed)
    signal accepted(string text)

    ready: complaint === ""
    buttons: [{ id: "cancel", label: T.x_cancel }, { id: "ok", label: T.x_ok, suggested: true }]
    onChosen: id => {
        const text = typed;
        close();
        if (id === "ok")
            accepted(text);
    }
    // Text is what is asked for here: the keyboard of the phone may come.
    onOpened: {
        if (multiline) {
            area.forceActiveFocus();
        } else {
            field.forceActiveFocus();
            field.selectAll();
        }
    }

    TextField {
        id: field
        visible: !root.multiline
        width: parent.width
        text: root.value
        // The hint has its own line under it.
        placeholderText: ""
        inputMethodHints: Qt.ImhNoPredictiveText
        onAccepted: root.accept()
        Accessible.name: root.title
    }
    Rectangle {
        visible: root.multiline
        width: parent.width
        height: Math.min(280, Math.max(160, area.implicitHeight))
        radius: 12
        color: theme.background
        border.width: 1
        border.color: area.activeFocus ? theme.primary : theme.outline
        Flickable {
            anchors.fill: parent
            anchors.margins: 1
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            TextArea.flickable: TextArea {
                id: area
                text: root.multiline ? root.value : ""
                wrapMode: TextEdit.Wrap
                font.family: "monospace"
                font.pixelSize: 13
                padding: 10
                background: null
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                Accessible.name: root.title
            }
            ScrollBar.vertical: Bar {}
        }
    }
    Label {
        visible: text
        width: parent.width
        text: root.hint
        font.pixelSize: 13
        opacity: 0.7
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
    }
    Label {
        visible: text
        width: parent.width
        text: root.complaint
        color: theme.error
        font.pixelSize: 13
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
    }
}
