// The search in the catalogue of AutoEq. With `graphic` it answers the text of
// the graphic equalizer of the headphones chosen; without, their measurement
// becomes the one in use, and the answer only says so.
import QtQuick
import QtQuick.Controls.Material
import ".."

AppPage {
    id: root

    property bool graphic: false

    title: T.autoeq_search
    onClosed: catalogue.leave()
    // Here the keyboard is what the person came for.
    StackView.onActivated: field.forceActiveFocus()

    function problem(reason) { return T.x_no_network + (reason ? "\n" + reason : ""); }

    Connections {
        target: catalogue
        function onPicked(text) { root.finish(text); }
        function onFailed(error) { ui.inform(T.autoeq_search, root.problem(error)); }
    }
    Timer {
        id: pause
        interval: 250
        onTriggered: catalogue.search(field.text)
    }

    body: Item {
        anchors.fill: parent

        // It stays in sight while the results scroll under it.
        TextField {
            id: field
            anchors.horizontalCenter: parent.horizontalCenter
            y: 6
            width: Math.min(640, parent.width) - 24
            height: 48
            leftPadding: 46
            rightPadding: 46
            topPadding: 8
            bottomPadding: 8
            verticalAlignment: Text.AlignVCenter
            color: theme.onBackground
            font.pixelSize: 15
            inputMethodHints: Qt.ImhNoPredictiveText
            Accessible.name: T.autoeq_enter_model
            onTextChanged: pause.restart()
            onAccepted: {
                pause.stop();
                catalogue.search(text);
            }
            background: Rectangle {
                radius: 14
                color: Qt.alpha(theme.onSurface, 0.08)
                border.width: field.activeFocus ? 2 : 0
                border.color: theme.primary
            }
            Icon {
                anchors.left: parent.left
                anchors.leftMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                name: "search"
                size: 20
                color: theme.onBackground
                opacity: 0.7
            }
            Label {
                visible: !field.text && !field.preeditText
                anchors.fill: parent
                anchors.leftMargin: 46
                anchors.rightMargin: 14
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignLeft
                text: T.autoeq_enter_model
                color: theme.onBackground
                opacity: 0.6
                font.pixelSize: 15
                elide: Text.ElideRight
            }
            IconButton {
                visible: field.text
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                name: "close"
                size: 20
                text: T.eq_preset_clear
                onClicked: field.clear()
            }
        }
        ListView {
            id: list
            anchors.top: field.bottom
            anchors.topMargin: 6
            anchors.bottom: parent.bottom
            width: parent.width
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            topMargin: 6
            bottomMargin: 20
            model: catalogue.results
            enabled: !catalogue.picking
            onModelChanged: Qt.callLater(positionViewAtBeginning) // the header changes with it
            ScrollBar.vertical: Bar {}
            header: Item {
                width: ListView.view.width
                height: message.visible ? message.height + (list.count ? 8 : 0) : 0
                EmptyLabel {
                    id: message
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(640, parent.width) - 24
                    visible: text
                    text: {
                        switch (catalogue.state) {
                        case "loading": return T.preparing;
                        case "failed": return root.problem(catalogue.error);
                        case "none": return T.autoeq_no_results;
                        case "results": return catalogue.partial ? app.tf(T.autoeq_partial_results_warning, [catalogue.results.length]) : "";
                        default: return T.x_autoeq_source;
                        }
                    }
                    background: Rectangle {
                        radius: 18
                        color: theme.card
                    }
                }
            }
            delegate: Item {
                id: line
                required property var modelData
                required property int index
                width: ListView.view.width
                height: row.height
                // One card made of all the rows.
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(640, parent.width) - 24
                    height: parent.height
                    color: theme.card
                    Material.foreground: theme.onSurface
                    topLeftRadius: line.index === 0 ? 18 : 0
                    topRightRadius: topLeftRadius
                    bottomLeftRadius: line.index === list.count - 1 ? 18 : 0
                    bottomRightRadius: bottomLeftRadius
                    ActionRow {
                        id: row
                        title: line.modelData.name
                        // One at a time; the row says what is happening.
                        subtitle: catalogue.picking === line.modelData.path ? T.preparing : line.modelData.by
                        onActivated: catalogue.pick(line.modelData, root.graphic)
                    }
                }
            }
        }
    }
}
