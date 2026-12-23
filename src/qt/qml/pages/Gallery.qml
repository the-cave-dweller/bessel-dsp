// For who works on the interface: every kind of dialog, a page that answers
// and the changes of language and theme. Reachable only with
// JAMESDSP_OPEN=gallery or gallery:confirm, gallery:prompt…
import QtQuick
import QtQuick.Controls.Material
import ".."

AppPage {
    id: root

    title: "Gallery"

    readonly property string lorem: "A long text that has to wrap in a narrow window, to see where its lines end and what is left for the buttons."
    readonly property var kinds: ({
        inform: () => ui.inform("Inform", lorem),
        endless: () => ui.inform("Endless", Array(30).fill(lorem).join("\n\n")),
        confirm: () => ui.confirm(T.revert_confirmation_title, T.revert_confirmation, () => ui.toast("yes")),
        ask: () => ui.ask(T.x_profiles_manage, T.x_profiles_manage_text,
                          [{ id: "", label: T.x_cancel }, { id: "copy", label: T.device_profile_manage_copy },
                           { id: "delete", label: T.device_profile_manage_delete, destructive: true }], id => ui.toast("answer: " + id)),
        prompt: () => ui.prompt("Prompt", "12", typed => ui.toast(typed), { hint: "0 … 10", check: s => app.typed(s) <= 10 ? "" : T.slider_dialog_format_error }),
        multiline: () => ui.prompt("Multiline", "GraphicEQ: 20 0; 100 3;\n" + lorem, typed => ui.toast(typed), { hint: "f g; f g", multiline: true }),
        choose: () => ui.choose("Choose", [{ value: "a", text: T.x_buffer_short, detail: T.x_buffer_short_text },
                                           { value: "b", text: T.x_buffer_balanced, detail: T.x_buffer_balanced_text },
                                           { value: "c", text: T.x_buffer_long, detail: T.x_buffer_long_text }], "b", v => ui.toast(v)),
        many: () => ui.chooseMany("Choose many", [1, 2, 3].map(i => ({ value: String(i), text: "Option " + i })), "", v => ui.toast(v.join(", "))),
        menu: () => ui.menu(anchor, [{ text: "One", icon: "add", run: () => ui.toast("one") }, { text: "Two", icon: "delete", run: () => ui.toast("two") }]),
        stacked: () => ui.confirm("First", lorem, () => {}, { action: "Second…" }) || ui.prompt("Second", "", () => {}, {}),
        toast: () => { ui.toast("Short"); ui.toast(lorem); },
        file: () => ui.openFiles("Files", [".irs", ".wav"], true, paths => ui.toast(paths.join("\n"))),
        answer: () => nav.open("gallery", { answers: true }, result => ui.toast("result: " + JSON.stringify(result))),
        language: () => prefs.language = prefs.language === "de" ? "es" : "de",
        theme: () => prefs.theme = prefs.theme === "honey" ? "default" : "honey",
        save: () => ui.saveFile("name with space.txt", path => ui.toast(path))
    })
    property bool answers: false
    askLeave: answers ? leave => ui.confirm("Leave?", lorem, leave) : null
    Component.onCompleted: if (kinds[argument]) kinds[argument]()

    Section {
        title: "Dialogs"
        Repeater {
            model: Object.keys(root.kinds)
            ActionRow {
                required property string modelData
                title: modelData
                arrow: true
                onActivated: root.kinds[modelData]()
            }
        }
    }
    TextButton { visible: root.answers; text: "Finish"; suggested: true; onClicked: root.finish({ file: "DDC/a.vdc" }) }
    TextButton { id: anchor; text: "Anchor of the menu"; onClicked: root.kinds.menu() }
}
