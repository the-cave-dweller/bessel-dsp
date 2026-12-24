// What the editors of the graphic and the parametric equalizer share: chips
// with actions, the curve, and a card that is either the list of items or the
// editor of one of them.
//
// An item is an object with `freq` and more. What is edited is kept, and
// written to the setting, when it is finished; until then only the curve
// shows it.
import QtQuick
import QtQuick.Controls.Material

AppPage {
    id: root

    property string key             // the setting
    property var parse              // function(text) → items
    property var format             // function(items) → text
    property var columns            // function(item) → the texts of its row
    property var detail: () => ""   // function(item) → the second line
    property Component fields       // NumberFields and others of the item being edited
    property alias chips: chips.content
    property alias extra: extra.data // between the curve and the list
    property string previewTitle
    property string listTitle
    property string editorTitle
    property string emptyText
    property string removeText
    property string cancelText
    property string doneText
    property string leaveTitle
    property string leaveText

    property var items: []
    property int editing: -1
    readonly property var current: editing >= 0 && editing < items.length ? items[editing] : null
    // The same for who is made by the change of `editing`, before the bindings.
    function now() { return items[editing]; }
    property var copy: null         // the item as it was
    property bool fresh: false      // it was just added
    property string saved
    property real place: 0          // of the list

    // Another profile may be loaded behind the page, when the output changes:
    // writing the old items over it would lose it.
    readonly property string stored: dsp[key]
    onStoredChanged: if (stored !== saved) load()
    Component.onCompleted: load()

    function load() {
        saved = dsp[key];
        editing = -1;
        items = parse(saved);
    }
    function sorted(list) { return list.slice().sort((a, b) => a.freq - b.freq); }
    function store() {
        items = sorted(items);
        saved = format(items);
        dsp[key] = saved;
    }
    function replace(list) {
        editing = -1;
        items = list;
        store();
    }
    function add(item) {
        if (editing >= 0 && !keep())
            return;
        const list = sorted(items.concat([item]));
        items = list;
        edit(list.indexOf(item));
        fresh = true;
    }
    function edit(at) {
        editing = -1;               // the fields are made again
        copy = items[at];
        fresh = false;
        editing = at;
    }
    // A value of the item being edited.
    function change(name, value) {
        const list = items.slice();
        list[editing] = Object.assign({}, list[editing], { [name]: value });
        items = list;
    }
    // Keeps what was edited. False when some value is not good.
    property int last: 0            // where the item just finished is
    function keep() {
        let good = true;
        for (const field of editor.item ? editor.item.children : [])
            if (field.check)
                good = field.check() && good;
        if (!good)
            return false;
        const item = items[editing], list = sorted(items);
        last = list.indexOf(item);
        editing = -1;
        items = list;
        store();
        return true;
    }
    // Leaves the item as it was, or without it when it was new.
    function discard() {
        if (editing < 0)
            return;
        const list = items.slice();
        if (fresh)
            list.splice(editing, 1);
        else
            list[editing] = copy;
        editing = -1;
        items = list;
        store();
    }
    function remove(at) {
        const list = items.slice();
        list.splice(at, 1);
        items = list;
        store();
    }
    function neighbour(d) {
        if (keep())
            edit(Math.max(0, Math.min(items.length - 1, last + d)));
    }

    askLeave: leave => {
        if (editing < 0 || keep())
            leave();
        else
            ui.confirm(leaveTitle, leaveText, () => { discard(); leave(); }, { action: cancelText, destructive: true });
    }

    ChipRow { id: chips }

    component Panel: Rectangle {
        default property alias inside: inner.data
        width: parent ? parent.width : 0
        height: inner.height
        radius: 18
        color: theme.card
        Material.foreground: theme.onSurface
        Column {
            id: inner
            width: parent.width
        }
    }
    component Head: Label {
        width: parent ? parent.width : 0
        leftPadding: 18
        rightPadding: 14
        topPadding: 12
        bottomPadding: 10
        color: theme.onSurface
        opacity: 0.6
        font.pixelSize: 15
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
        Accessible.role: Accessible.Heading
    }

    Panel {
        Head { text: root.previewTitle }
        Curve {
            width: parent.width
            height: 190
            kind: root.key
            text: root.format(root.items)
            Accessible.role: Accessible.Graphic
            Accessible.name: root.previewTitle
        }
        Item { width: 1; height: 10 }
    }
    Panel {
        visible: extra.children.length > 0
        Column {
            id: extra
            x: 18
            width: parent.width - 36
        }
    }
    Panel {
        // ------------------------------------------------------ the list
        Head {
            visible: root.editing < 0
            text: root.listTitle
        }
        EmptyLabel {
            visible: root.editing < 0 && root.items.length === 0
            text: root.emptyText
        }
        // A long list scrolls by itself, so the curve stays near.
        ListView {
            id: list
            readonly property bool tall: root.items.length > 5
            visible: root.editing < 0 && root.items.length > 0
            width: parent.width
            height: tall ? 310 : contentHeight
            interactive: tall
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            model: root.editing < 0 ? root.items : []
            // The place in the list survives deleting or editing an item.
            onModelChanged: if (count > 0) restore()
            function restore() {
                forceLayout();
                contentY = Math.max(0, Math.min(root.place, contentHeight - height));
            }
            ScrollBar.vertical: Bar {}
            delegate: AbstractButton {
                id: line
                required property var modelData
                required property int index
                readonly property string more: root.detail(modelData)

                width: ListView.view.width
                height: 56
                focusPolicy: Qt.TabFocus
                text: root.columns(modelData).concat(more ? [more] : []).join(", ")
                onClicked: {
                    root.place = list.contentY;
                    root.edit(index);
                }
                contentItem: Item {
                    Column {
                        anchors.left: parent.left
                        anchors.leftMargin: 18
                        anchors.right: bin.left
                        anchors.verticalCenter: parent.verticalCenter
                        Row {
                            width: parent.width
                            spacing: 4
                            Repeater {
                                model: root.columns(line.modelData)
                                Label {
                                    required property string modelData
                                    width: Math.max(86, implicitWidth)
                                    text: modelData
                                    color: theme.onSurface
                                    font.pixelSize: 15
                                    font.features: { "tnum": 1 }
                                    horizontalAlignment: Text.AlignLeft
                                }
                            }
                        }
                        Label {
                            visible: text
                            width: parent.width
                            text: line.more
                            color: theme.onSurface
                            opacity: 0.65
                            font.pixelSize: 12
                            horizontalAlignment: Text.AlignLeft
                            elide: Text.ElideRight
                        }
                    }
                    IconButton {
                        id: bin
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        name: "delete"
                        text: root.removeText
                        onClicked: {
                            root.place = list.contentY;
                            root.remove(line.index);
                        }
                    }
                }
                background: Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    radius: 12
                    color: Qt.alpha(theme.onSurface, line.down ? 0.1 : 0)
                    border.width: line.visualFocus ? 2 : 0
                    border.color: theme.primary
                }
            }
        }
        // ---------------------------------------------------- one of them
        Item {
            visible: root.editing >= 0
            width: parent.width
            height: Math.max(54, title.height)
            Head {
                id: title
                anchors.left: parent.left
                anchors.right: up.left
                anchors.verticalCenter: parent.verticalCenter
                width: undefined
                opacity: 1
                text: root.editorTitle
            }
            IconButton {
                id: up
                anchors.right: down.left
                anchors.verticalCenter: parent.verticalCenter
                name: "keyboard_arrow_up"
                text: T.geq_previous_node
                onClicked: root.neighbour(-1)
            }
            IconButton {
                id: down
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                name: "keyboard_arrow_down"
                text: T.geq_next_node
                onClicked: root.neighbour(1)
            }
        }
        Loader {
            id: editor
            x: 18
            width: parent.width - 36
            active: root.editing >= 0
            visible: active
            sourceComponent: root.fields
        }
        Item {
            visible: root.editing >= 0
            width: parent.width
            height: 64
            Row {
                anchors.right: parent.right
                anchors.rightMargin: 14
                y: 8
                spacing: 8
                TextButton { text: root.cancelText; onClicked: root.discard() }
                TextButton { text: root.doneText; suggested: true; onClicked: root.keep() }
            }
        }
        Item { width: 1; height: 8 }
    }
}
