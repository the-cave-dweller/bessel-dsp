// A screen: a bar with the way back, the title and actions, and under it
// either a column that scrolls (its children) or a `body` that takes the
// whole room and scrolls by itself.
//
// Opened with nav.open(name, params, done). finish(result) leaves it and
// calls done; leave() leaves it without an answer; back() is what the arrow
// does, and asks `askLeave` first when there is one.
import QtQuick
import QtQuick.Controls.Material

Item {
    id: root

    property string title
    property string argument        // what follows the colon in the name of the screen
    property int navId: 0           // set by nav
    property int side: 0
    property bool main: false       // the first page: no way back, the title in the centre
    default property alias content: column.data
    property alias body: body.data
    property alias actions: actions.data
    property alias footer: footer.data
    property alias gap: column.spacing
    readonly property alias flickable: flickable
    // function(leave): asked before leaving; it calls leave() if the answer is yes.
    property var askLeave
    signal closed()                 // it left the screen

    function back() {
        if (main)
            return;
        if (askLeave)
            askLeave(() => root.leave());
        else
            leave();
    }
    function leave() {
        const stack = StackView.view;
        // With pages over this one, they go too.
        if (stack && StackView.index > 0)
            stack.pop(stack.get(StackView.index - 1));
    }
    function finish(result) {
        const id = navId;
        leave();
        nav.answer(id, result);
    }
    StackView.onRemoved: {
        closed();
        nav.gone(navId);
    }

    Accessible.role: Accessible.Pane
    Accessible.name: title

    Rectangle {
        anchors.fill: parent
        color: theme.background
    }
    Item {
        id: header
        width: parent.width
        height: Math.max(54, label.implicitHeight + 12)

        IconButton {
            id: arrow
            visible: !root.main
            x: 4
            anchors.left: parent.left
            anchors.leftMargin: 4
            anchors.verticalCenter: parent.verticalCenter
            name: "arrow_back"
            rotation: app.rtl ? 180 : 0
            text: T.x_back
            onClicked: root.back()
        }
        Label {
            id: label
            anchors.left: root.main ? parent.left : arrow.right
            anchors.leftMargin: root.main ? 16 : 6
            anchors.right: root.main ? parent.right : actions.left
            anchors.rightMargin: root.main ? 16 : 6
            anchors.verticalCenter: parent.verticalCenter
            text: root.title
            font.pixelSize: root.main ? 16 : 18
            font.weight: root.main ? Font.Bold : Font.DemiBold
            horizontalAlignment: root.main ? Text.AlignHCenter : Text.AlignLeft
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            Accessible.role: Accessible.Heading
        }
        Row {
            id: actions
            anchors.right: parent.right
            anchors.rightMargin: 4
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    Flickable {
        id: flickable
        anchors.top: header.bottom
        anchors.bottom: footer.top
        width: parent.width - root.side
        visible: column.children.length > 0
        contentHeight: column.height + 26
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: Bar {}

        Column {
            id: column
            anchors.horizontalCenter: parent.horizontalCenter
            y: 6
            width: Math.min(640, flickable.width) - 24
            spacing: 14
        }
    }
    Item {
        id: body
        anchors.top: header.bottom
        anchors.bottom: footer.top
        anchors.right: parent.right
        width: root.side || parent.width
        visible: children.length > 0
    }
    Item {
        id: footer
        anchors.bottom: parent.bottom
        width: parent.width
        // Not childrenRect: it is empty while another page covers this one, and
        // the page would move under it.
        height: children.length ? children[0].height : 0
    }
}
