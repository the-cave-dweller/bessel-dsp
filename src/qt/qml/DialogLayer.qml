// Shows what is asked for through `ui` (see Ui.h) and the sheets of `nav`.
// Each dialog is made when it is needed and destroyed when it closes; one
// asked for from another goes on top of it.
import QtQuick
import QtQuick.Controls.Material

Item {
    id: root

    property var shown: []          // the ones open, the last on top

    function made(component, properties) {
        const dialog = component.createObject(root, properties);
        shown.push(dialog);
        dialog.closed.connect(() => {
            shown = shown.filter(other => other !== dialog);
            dialog.destroy();
            // One that closes gives the focus to what had it before, also when
            // its answer opened another: the back key would leave the page.
            Qt.callLater(focusTop);
        });
        dialog.open();
        return dialog;
    }

    function focusTop() {
        const top = shown[shown.length - 1];
        if (top && !top.activeFocus)
            top.forceActiveFocus();
    }

    Component { id: askDialog; DialogBox {} }
    Component { id: promptDialog; PromptDialog {} }
    Component { id: chooseSheet; ChooseSheet {} }
    Component { id: chooseManyDialog; ChooseManyDialog {} }
    Component { id: appMenu; AppMenu {} }

    Toasts { id: toasts }

    function pick(id, properties, several) {
        const component = Qt.createComponent("FilePicker.qml");
        if (component.status !== Component.Ready) {
            ui.dismissed(id);
            ui.inform(T.x_failed, component.errorString());
            return;
        }
        const dialog = component.createObject(root, properties);
        dialog.picked.connect(paths => ui.answer(id, several ? paths : paths[0]));
        dialog.done.connect(() => {
            ui.dismissed(id); // nothing, if there was an answer
            dialog.destroy();
        });
    }

    Connections {
        target: ui
        function onToasted(text) { toasts.add(text); }
        function onShow(id, kind, spec) {
            let dialog = null;
            switch (kind) {
            case "ask":
                dialog = root.made(askDialog, { title: spec.title, text: spec.text, buttons: spec.answers });
                dialog.chosen.connect(answer => {
                    dialog.close();
                    ui.answer(id, answer);
                });
                break;
            case "prompt":
                dialog = root.made(promptDialog, { title: spec.title, value: spec.value, hint: spec.hint, multiline: spec.multiline,
                                                   check: text => ui.check(id, text) });
                dialog.accepted.connect(text => ui.answer(id, text));
                break;
            case "choose":
                dialog = root.made(chooseSheet, { title: spec.title, options: spec.options, current: spec.current });
                dialog.picked.connect(value => ui.answer(id, value));
                break;
            case "chooseMany":
                dialog = root.made(chooseManyDialog, { title: spec.title, options: spec.options, action: spec.action });
                dialog.accepted.connect(values => ui.answer(id, values));
                break;
            case "menu":
                dialog = root.made(appMenu, { parent: spec.anchor, items: spec.items });
                dialog.picked.connect(index => ui.answer(id, index));
                break;
            case "openFiles":
                root.pick(id, { title: spec.title, extensions: spec.extensions, several: spec.several }, true);
                return;
            case "saveFile":
                root.pick(id, { save: true, name: spec.name }, false);
                return;
            }
            dialog.closed.connect(() => ui.dismissed(id));
        }
    }
    Connections {
        target: nav
        function onOpeningSheet(file, properties) {
            const component = Qt.createComponent(file);
            if (component.status !== Component.Ready) {
                console.warn(component.errorString());
                return;
            }
            const sheet = root.made(component, properties);
            sheet.closed.connect(() => nav.gone(properties.navId));
        }
    }
}
