// The files of an effect, or the presets: `library:DDC`, `library:Presets`…
// It answers "DDC/name.vdc", or "" for none.
import QtQuick
import QtQuick.Controls.Material
import BesselDSP.Library
import ".."

AppPage {
    id: root

    property string current         // "DDC/name.vdc"
    property bool none: false       // offer to use no file
    readonly property string folder: argument
    readonly property bool presets: folder === "Presets"
    readonly property bool scripts: folder === "Liveprog"

    title: folder === "Convolver" ? T.convolver_impulse : folder === "DDC" ? T.ddc_file : scripts ? T.liveprog_file : T.action_presets

    function pick(file) {
        if (!presets)
            finish(file ? folder + "/" + file : "");
        else if (library.loadPreset(file))
            leave();
    }
    function menuOf(anchor, file) {
        const items = [];
        if (presets)
            items.push({ text: T.filelibrary_context_load, icon: "check", run: () => root.pick(file) });
        if (scripts)
            items.push({ text: T.filelibrary_context_edit, icon: "edit", run: () => nav.open("editor:" + file) });
        if (presets)
            items.push({ text: T.filelibrary_context_overwrite, icon: "save", run: () => library.overwritePreset(file) });
        items.push({ text: T.filelibrary_context_rename, icon: "edit", run: () => library.rename(root.folder, file) },
                   { text: T.filelibrary_context_duplicate, icon: "add", run: () => library.duplicate(root.folder, file) },
                   { text: T.x_save_copy, icon: "launch", run: () => library.saveCopy(root.folder, file) },
                   { text: T.filelibrary_context_delete, icon: "delete", run: () => library.remove(root.folder, file) });
        ui.menu(anchor, items);
    }

    Connections {
        target: library
        function onMoved(from, to) {
            if (root.current === from)
                root.current = to;
        }
        function onScriptMade(file) { nav.open("editor:" + file); }
    }

    actions: [
        IconButton {
            id: add
            readonly property bool several: root.presets || root.scripts
            name: several ? "add" : "download"
            text: several ? T.add : T.action_import
            onClicked: {
                const fromFile = { text: T.action_import, icon: "download", run: () => library.importFiles(root.folder) };
                if (root.presets)
                    ui.menu(add, [{ text: T.filelibrary_context_new_preset, icon: "add", run: () => library.newPreset() }, fromFile]);
                else if (root.scripts)
                    ui.menu(add, [{ text: T.x_new_script, icon: "add", run: () => library.newScript() }, fromFile]);
                else
                    fromFile.run();
            }
        },
        IconButton {
            name: "launch"
            text: T.x_open_folder
            onClicked: library.openFolder(root.folder)
        }
    ]

    body: Item {
        anchors.fill: parent

        HintField {
            id: search
            visible: files.total >= 8
            anchors.horizontalCenter: parent.horizontalCenter
            y: 6
            width: list.rowWidth
            hint: T.app_list_search
            name: "search"
        }
        ListView {
            id: list

            readonly property real rowWidth: Math.min(640, width) - 24

            anchors.fill: parent
            anchors.topMargin: search.visible ? search.height + 12 : 0
            topMargin: 6
            bottomMargin: 20
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: Bar {}
            model: FileList {
                id: files
                folder: root.folder
                none: root.none
                wanted: search.visible ? search.text : ""
            }
            delegate: Item {
                id: slot

                required property string file
                required property int index
                readonly property bool first: index === 0
                readonly property bool last: index === list.count - 1
                readonly property bool chosen: file ? root.current === root.folder + "/" + file : !root.current

                width: list.width
                // Not by the index: a height that changes while rows are removed
                // leaves the removed ones on the screen.
                height: row.height

                // All of them make one card.
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: list.rowWidth
                    height: parent.height
                    color: theme.card
                    topLeftRadius: slot.first ? 18 : 0
                    topRightRadius: slot.first ? 18 : 0
                    bottomLeftRadius: slot.last ? 18 : 0
                    bottomRightRadius: slot.last ? 18 : 0
                    Material.foreground: theme.onSurface

                    ActionRow {
                        id: row
                        height: Math.max(54, implicitHeight)
                        title: slot.file ? app.stem(slot.file) : T.x_none
                        Accessible.role: root.presets ? Accessible.Button : Accessible.RadioButton
                        Accessible.checked: !root.presets && slot.chosen
                        onActivated: root.pick(slot.file)
                        start: Rectangle {
                            visible: !root.presets
                            width: visible ? 22 : 0
                            height: 22
                            radius: 11
                            color: "transparent"
                            border.width: 2
                            border.color: slot.chosen ? theme.primary : theme.outline
                            Rectangle {
                                anchors.centerIn: parent
                                visible: slot.chosen
                                width: 12
                                height: 12
                                radius: 6
                                color: theme.primary
                            }
                        }
                        IconButton {
                            id: more
                            visible: slot.file
                            name: "more_vert"
                            text: T.x_more + ": " + row.title
                            onClicked: root.menuOf(more, slot.file)
                        }
                    }
                    Rectangle {
                        visible: !slot.last
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 1
                        color: Qt.alpha(theme.outline, 0.2)
                    }
                }
            }
        }
        EmptyLabel {
            visible: files.count === 0
            anchors.top: list.top
            text: files.total ? T.autoeq_no_results : root.presets ? T.filelibrary_no_presets : T.x_empty_folder
        }
    }
}
