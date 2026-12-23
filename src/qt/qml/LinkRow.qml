// A row that opens an address in the browser.
import QtQuick

ActionRow {
    property string address

    Accessible.role: Accessible.Link
    onActivated: app.openLink(address)
    Icon { name: "launch"; size: 18 }
}
