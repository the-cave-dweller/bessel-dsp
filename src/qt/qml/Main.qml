// The window: the pages one over another, and the dialogs over them.
import QtQuick
import QtQuick.Controls.Material

ApplicationWindow {
    id: root

    title: "BesselDSP"
    minimumWidth: 320
    minimumHeight: 400
    color: theme.background

    Material.theme: theme.dark ? Material.Dark : Material.Light
    Material.primary: theme.primary
    Material.accent: theme.primary
    Material.background: theme.background
    Material.foreground: theme.onBackground

    StackView {
        id: stack

        property string last // name of the page on top

        anchors.fill: parent
        focus: true
        LayoutMirroring.enabled: app.rtl
        LayoutMirroring.childrenInherit: true
        initialItem: MainPage {}

        // Dialogs take these keys first: they have the focus while open.
        Keys.onEscapePressed: event => root.goBack(event)
        Keys.onBackPressed: event => root.goBack(event)
        Keys.onPressed: event => {
            if (event.matches(StandardKey.Back))
                root.goBack(event);
        }
    }
    // A dialog opened from another one that was closing may leave the focus
    // nowhere, and then the back key would do nothing.
    onActiveChanged: Qt.callLater(keepFocus)
    onActiveFocusItemChanged: Qt.callLater(keepFocus)
    function keepFocus() {
        if (active && (!activeFocusItem || !activeFocusItem.parent || activeFocusItem === contentItem))
            stack.forceActiveFocus();
    }
    function goBack(event) {
        event.accepted = stack.depth > 1;
        if (event.accepted)
            stack.currentItem.back();
    }

    DialogLayer { anchors.fill: parent }

    Connections {
        target: nav
        function onOpening(name, file, properties) {
            // The second touch of a double one.
            if (stack.busy && stack.last === name) {
                nav.gone(properties.navId);
                return;
            }
            stack.last = name;
            stack.push(file, properties);
        }
    }
}
