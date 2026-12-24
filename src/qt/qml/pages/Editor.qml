// The editor of scripts, with what they print under the code: `editor:FILE`.
import QtQuick
import QtQuick.Controls.Material
import BesselDSP.Liveprog
import ".."

AppPage {
    id: root

    readonly property bool wide: width >= 560
    readonly property point at: script.placeOf(area.cursorPosition)
    readonly property string place: app.tf(T.editor_source_position, [at.y, at.x])
    property bool opened: false
    property bool asking: false

    title: app.stem(argument) + (script.changed ? " •" : "")

    ScriptEditor {
        id: script
        dark: theme.dark
        onProblem: text => ui.toast(text)
        onEnabled: ui.toast(T.editor_liveprog_enabled)
        onDropped: height => {
            if (!output.follow)
                output.contentY = Math.max(0, output.contentY - height);
        }
        onSaid: output.toEnd()
        // The window was going to close: it does once there is an answer.
        onClosing: root.askLeave(() => {
            script.letGo();
            Qt.callLater(() => root.Window.window.close());
        })
    }
    Component.onCompleted: {
        app.editing = true;
        opened = script.open(argument, area.textDocument, printed.textDocument);
        area.cursorPosition = 0;
    }
    StackView.onActivated: {
        if (opened) {
            script.guard(Window.window);
        } else {
            ui.toast(T.editor_open_fail);
            leave();
        }
    }
    onClosed: {
        app.editing = false;
        script.letGo();
    }

    askLeave: leave => {
        if (!script.changed) {
            leave();
            return;
        }
        if (asking)
            return;
        asking = true;
        ui.ask(T.editor_save_prompt_title, T.editor_save_prompt,
               [{ id: "stay", label: T.x_cancel }, { id: "discard", label: T.geq_cancel, destructive: true },
                { id: "save", label: T.editor_save, suggested: true }], answer => {
            root.asking = false;
            if (answer === "discard" || (answer === "save" && script.save()))
                leave();
        });
    }

    function run() {
        if (!script.save())
            return;
        script.clearOutput();
        output.follow = true;
        const off = !dsp.powered_on;
        if (!off && (status.state === "idle" || status.state === "running")) {
            script.launch();
            return;
        }
        const answers = [{ id: "close", label: T.close }];
        if (off)
            answers.push({ id: "on", label: T.x_turn_on, suggested: true });
        ui.ask(T.editor_engine_down_title, T.editor_engine_down, answers, answer => {
            if (answer !== "on")
                return;
            dsp.powered_on = true;
            script.launch();
        });
    }
    function undo() {
        if (area.canUndo)
            area.undo();
        else
            ui.toast(T.editor_cannot_undo);
    }
    function redo() {
        if (area.canRedo)
            area.redo();
        else
            ui.toast(T.editor_cannot_redo);
    }
    function toggleFind() {
        findBar.visible = !findBar.visible;
        if (!findBar.visible) {
            area.forceActiveFocus();
            return;
        }
        const chosen = area.selectedText;
        if (chosen && !/[\n\u2029]/.test(chosen))
            what.text = chosen;
        what.forceActiveFocus();
        what.selectAll();
        focusAgain.start();
    }
    // Asked for from the menu, the focus goes back to where it was before the
    // menu once it has faded out.
    Timer {
        id: focusAgain
        interval: 120
        onTriggered: {
            if (findBar.visible && !by.activeFocus)
                what.forceActiveFocus();
        }
    }
    function jump(forward) {
        if (!what.text)
            return;
        const found = script.find(what.text, forward, area.selectionStart, area.selectionEnd);
        if (found.x < 0) {
            ui.toast(T.autoeq_no_results);
            return;
        }
        area.select(found.x, found.x + found.y);
        code.showCursor();
    }
    function replace() {
        if (!what.text)
            return;
        // Only a selection that is a match is replaced; the first press just finds one.
        const after = script.replace(what.text, by.text, area.selectionStart, area.selectionEnd);
        if (after >= 0)
            area.cursorPosition = after;
        jump(true);
    }
    function replaceAll() {
        if (!what.text)
            return;
        if (!script.replaceAll(what.text, by.text)) {
            ui.toast(T.autoeq_no_results);
            return;
        }
        area.cursorPosition = 0;
        code.showCursor();
    }
    function openMenu(anchor) {
        const items = [];
        if (!wide)
            items.push({ text: T.undo, icon: "undo", run: () => root.undo() }, { text: T.redo, icon: "redo", run: () => root.redo() });
        items.push({ text: T.editor_find_and_replace, icon: "find_replace", run: () => root.toggleFind() },
                   { text: T.editor_text_size, icon: "format_size",
                     run: () => ui.choose(T.editor_text_size, ["11", "12", "13", "14", "16", "18", "20"].map(s => ({ value: s, text: s })),
                                          String(prefs.editor_size), size => prefs.editor_size = size) },
                   { text: T.editor_docs, icon: "help", run: () => app.openLink("https://github.com/james34602/EEL_VM#readme") });
        ui.menu(anchor, items);
    }

    Shortcut { sequences: ["Ctrl+S"]; onActivated: script.save() }
    Shortcut { sequences: ["Ctrl+F", "Ctrl+H"]; onActivated: root.toggleFind() }
    Shortcut { sequences: ["Ctrl+Return", "Ctrl+Enter"]; onActivated: root.run() }

    // Where the header has no room, undo and redo go to the menu and the
    // position to a corner of the code.
    actions: [
        Label {
            visible: root.wide
            anchors.verticalCenter: parent.verticalCenter
            rightPadding: 6
            text: root.place
            font.pixelSize: 13
            opacity: 0.7
        },
        IconButton { visible: root.wide; name: "undo"; text: T.undo; onClicked: root.undo() },
        IconButton { visible: root.wide; name: "redo"; text: T.redo; onClicked: root.redo() },
        IconButton { name: "play_arrow"; text: T.editor_run; onClicked: root.run() },
        IconButton { name: "save"; text: T.editor_save; onClicked: script.save() },
        IconButton { id: more; name: "more_vert"; text: T.x_more; onClicked: root.openMenu(more) }
    ]

    body: Item {
        anchors.fill: parent

        Column {
            id: findBar
            visible: false
            x: 8
            y: visible ? 2 : 0
            width: parent.width - 16
            height: visible ? implicitHeight : 0
            Keys.onEscapePressed: root.toggleFind()

            Row {
                width: parent.width
                spacing: 6
                HintField {
                    id: what
                    width: (parent.width - 46 - 12) / 2
                    hint: T.editor_search_keyword
                    onAccepted: root.jump(true)
                }
                HintField {
                    id: by
                    width: what.width
                    hint: T.editor_replacement
                    onAccepted: root.replace()
                }
                IconButton { name: "close"; text: T.close; onClicked: root.toggleFind() }
            }
            Item {
                width: parent.width
                height: Math.max(54, one.implicitHeight, all.implicitHeight) + 4
                Row {
                    id: arrows
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    IconButton { name: "keyboard_arrow_up"; text: T.editor_find_previous_match; onClicked: root.jump(false) }
                    IconButton { name: "keyboard_arrow_down"; text: T.editor_find_next_match; onClicked: root.jump(true) }
                }
                Row {
                    id: words
                    readonly property real room: parent.width - arrows.width - 14
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 6
                    TextButton {
                        id: one
                        // The shorter of the two leaves its room to the other.
                        width: Math.min(implicitWidth, Math.max(words.room / 2, words.room - all.implicitWidth))
                        text: T.x_replace
                        onClicked: root.replace()
                    }
                    TextButton {
                        id: all
                        width: Math.min(implicitWidth, Math.max(words.room / 2, words.room - one.implicitWidth))
                        text: T.editor_replace_all
                        onClicked: root.replaceAll()
                    }
                }
            }
        }

        // Code goes from left to right in every language.
        Rectangle {
            id: sheet
            anchors.top: findBar.bottom
            anchors.bottom: pane.top
            width: parent.width
            color: theme.card
            clip: true
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true

            FontMetrics {
                id: metrics
                font: area.font
            }
            LineNumbers {
                id: numbers
                readonly property int lines: script.lines
                readonly property real digit: metrics.advanceWidth("0")
                width: Math.ceil(digit * Math.max(2, String(lines).length)) + 16
                onLinesChanged: update()
                height: parent.height
                document: area.textDocument
                scrolled: code.contentY
                inset: area.topPadding
                font: area.font
                color: Qt.alpha(theme.onSurface, 0.5)
            }
            Flickable {
                id: code

                // The keyboard of the phone may have covered the line.
                onHeightChanged: if (area.activeFocus) Qt.callLater(showCursor)
                function showCursor() {
                    const r = area.cursorRectangle, gap = r.height;
                    if (r.y - gap < contentY)
                        contentY = Math.max(0, r.y - gap);
                    else if (r.y + r.height + gap > contentY + height)
                        contentY = Math.max(0, Math.min(contentHeight - height, r.y + r.height + gap - height));
                    if (r.x - 24 < contentX)
                        contentX = Math.max(0, r.x - 24);
                    else if (r.x + 24 > contentX + width)
                        contentX = Math.max(0, Math.min(contentWidth - width, r.x + 24 - width));
                }

                anchors.left: numbers.right
                anchors.right: parent.right
                height: parent.height
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: Bar {}
                ScrollBar.horizontal: Bar { height: 8 }

                contentWidth: area.width
                contentHeight: area.height

                // Not a TextArea: that one takes the focus as soon as a finger
                // lands, and from Qt 6.9 it has a menu only in English.
                TextEdit {
                    id: area
                    width: Math.max(code.width, contentWidth + leftPadding + rightPadding)
                    height: Math.max(code.height, contentHeight + topPadding + bottomPadding)
                    font.family: "monospace"
                    font.pixelSize: Math.max(6, prefs.editor_size)
                    color: theme.onSurface
                    selectionColor: theme.primary
                    selectedTextColor: theme.onPrimary
                    wrapMode: TextEdit.NoWrap
                    textFormat: TextEdit.PlainText
                    horizontalAlignment: TextEdit.AlignLeft
                    tabStopDistance: numbers.digit * 4
                    persistentSelection: true
                    selectByMouse: true
                    leftPadding: 6
                    rightPadding: 16
                    topPadding: 8
                    bottomPadding: 28
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                    Accessible.name: root.argument
                    onCursorRectangleChanged: if (activeFocus) Qt.callLater(code.showCursor)

                    // A finger may only want to scroll: the keyboard waits for
                    // it to leave where it landed.
                    activeFocusOnPress: false
                    TapHandler {
                        onTapped: {
                            area.forceActiveFocus();
                            Qt.inputMethod.show();
                        }
                        onLongPressed: area.offer(point.position.x, point.position.y)
                    }
                    TapHandler {
                        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                        onPressedChanged: if (pressed) area.forceActiveFocus()
                    }
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                        onTapped: point => area.offer(point.position.x, point.position.y)
                    }
                    // Qt would write a separator that is not the end of a line.
                    Keys.onPressed: event => {
                        const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                        if (!enter || !(event.modifiers & Qt.ShiftModifier))
                            return;
                        event.accepted = true;
                        remove(selectionStart, selectionEnd);
                        insert(cursorPosition, "\n");
                    }
                    // A phone has no other way to these.
                    function offer(x, y) {
                        const spot = positionAt(x, y);
                        if (spot < selectionStart || spot >= selectionEnd) {
                            cursorPosition = spot;
                            selectWord();
                        }
                        finger.x = x;
                        finger.y = y;
                        const items = [];
                        if (selectedText)
                            items.push({ text: T.copy, icon: "content_copy", run: () => area.copy() });
                        if (canPaste)
                            items.push({ text: T.paste, icon: "add", run: () => area.paste() });
                        if (selectedText)
                            items.push({ text: T.delete, icon: "delete", run: () => area.remove(area.selectionStart, area.selectionEnd) });
                        if (items.length)
                            ui.menu(finger, items);
                    }
                    Item {
                        id: finger
                        width: 1
                        height: 1
                    }
                }
            }
            Rectangle {
                visible: !root.wide
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 12
                width: corner.implicitWidth + 16
                height: corner.implicitHeight + 4
                radius: 8
                color: theme.surfaceVariant
                Label {
                    id: corner
                    anchors.centerIn: parent
                    text: root.place
                    color: theme.onSurfaceVariant
                    font.pixelSize: 12
                }
            }
        }

        // 120 px, less when the keyboard of the phone leaves no room.
        Item {
            id: pane
            anchors.bottom: parent.bottom
            width: parent.width
            height: Math.max(40, Math.min(120, parent.height - findBar.height - 120))
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true

            Rectangle {
                width: parent.width
                height: 1
                z: 1
                color: Qt.alpha(theme.onBackground, 0.15)
            }
            Flickable {
                id: output

                // Lines that arrive, and the old ones that go, move it as well;
                // only a person decides whether it stays at the end.
                property bool follow: true
                function toEnd() {
                    if (follow && !moving && !bar.pressed)
                        contentY = Math.max(0, contentHeight - height);
                }
                function decide() { follow = contentY + height > contentHeight - 12; }

                anchors.fill: parent
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                contentHeight: printed.height
                onMovementEnded: decide()
                onContentHeightChanged: toEnd()
                onHeightChanged: toEnd()
                ScrollBar.vertical: Bar {
                    id: bar
                    onPressedChanged: if (!pressed) output.decide()
                }
                TextEdit {
                    id: printed
                    width: output.width
                    readOnly: true
                    activeFocusOnPress: false
                    selectByMouse: true
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    horizontalAlignment: TextEdit.AlignLeft
                    font.family: "monospace"
                    font.pixelSize: 12
                    color: theme.onBackground
                    selectionColor: theme.primary
                    selectedTextColor: theme.onPrimary
                    leftPadding: 10
                    rightPadding: 10
                    topPadding: 6
                    bottomPadding: 6
                }
            }
        }
    }
}
