import QtQuick
import QtQuick.Controls.Basic

// Looks like ModelPanel, but presents an object or a value instead of a model.
Panel {
    id: root

    // names and values, e.g. properties of the object
    property var info: ({})

    // placed below the info
    property alias content: contentColumn.data

    kind: "Utility"

    body: Flickable {
        id: flickable

        anchors.fill: parent

        clip: true
        contentHeight: column.height
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {}

        Column {
            id: column

            width: flickable.width
            spacing: Theme.spacing

            InfoBox {
                width: parent.width
                entries: root.info
            }

            Column {
                id: contentColumn

                width: parent.width
                spacing: Theme.spacing
            }
        }
    }
}
