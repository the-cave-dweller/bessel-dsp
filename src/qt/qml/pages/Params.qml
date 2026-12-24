// What the active script lets one change.
import QtQuick
import QtQuick.Controls.Material
import BesselDSP.Liveprog
import ".."

AppPage {
    id: root

    title: app.stem(params.file)
    actions: IconButton {
        visible: params.restorable
        name: "settings_backup_restore"
        text: T.action_restore_defaults
        onClicked: params.restore()
    }

    ScriptParams {
        id: params
        onProblem: text => ui.toast(text)
    }
    // The file went away between the card and here.
    StackView.onActivated: {
        if (!params.found) {
            ui.toast(T.liveprog_not_found);
            leave();
        }
    }

    Label {
        visible: text
        width: parent.width
        leftPadding: 6
        rightPadding: 6
        text: params.description
        font.pixelSize: 13
        opacity: 0.7
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
    }
    Section {
        visible: params.found
        Repeater {
            model: params
            Loader {
                id: slot

                required property var model
                // The rows of the settings: here the store is the model.
                property Component list: ListRow {
                    store: slot.model
                    key: "value"
                    title: slot.model.text
                    names: slot.model.choices
                }
                property Component number: SliderRow {
                    store: slot.model
                    key: "value"
                    title: slot.model.text
                    from: slot.model.minimum
                    to: slot.model.maximum
                    step: slot.model.step
                    digits: slot.model.digits
                }

                width: parent.width
                sourceComponent: model.choices.length ? list : number
            }
        }
        EmptyLabel {
            visible: params.count === 0
            text: T.liveprog_additional_params_not_supported
        }
    }
}
